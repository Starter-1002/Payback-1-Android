# Harness Unicorn: carga el Mach-O ARMv6 de Payback y ejecuta funciones reales con shims HLE.
import struct, re, sys, os, time
from unicorn import *
from unicorn.arm_const import *
import os
ROOT=os.environ.get('PAYBACK_ROOT','/tmp/ipa/Payload/Payback.app')   # carpeta Payback.app (contiene Data/)
BIN=ROOT+'/Payback'
IIFILE=os.environ.get('PAYBACK_II','ii.txt')                         # salida de r2 'ii' (stubs de importacion)
d=open(BIN,'rb').read()
mu=Uc(UC_ARCH_ARM,UC_MODE_ARM)
mu.ctl_set_cpu_model(UC_CPU_ARM_1176)
if os.environ.get('PAYBACK_TCG_MB'): mu.ctl_set_tcg_buffer_size(int(os.environ['PAYBACK_TCG_MB'])*1024*1024)
if os.environ.get('PAYBACK_TLB')=='virtual': mu.ctl_set_tlb_mode(UC_TLB_VIRTUAL)
mu.reg_write(UC_ARM_REG_C1_C0_2, mu.reg_read(UC_ARM_REG_C1_C0_2) | (0xf<<20))   # acceso a cp10/cp11 (VFP)
mu.reg_write(UC_ARM_REG_FPEXC, 1<<30)                                          # FPEXC.EN
mu.mem_map(0x1000,0x1c3b000-0x1000,UC_PROT_ALL)
mu.mem_write(0x1000,d[0:0x30d000])
mu.mem_write(0x30e000,d[0x30d000:0x30d000+0x8000])
HEAP=0x20000000; mu.mem_map(HEAP,0x10000000,UC_PROT_ALL); heap_ptr=[HEAP]
STK=int(os.environ.get('PAYBACK_STK','0x7f000000'),0); mu.mem_map(STK,0x800000,UC_PROT_ALL)
RET=0xE0000000; mu.mem_map(RET,0x1000,UC_PROT_ALL)
STR=0x30000000; mu.mem_map(STR,0x10000,UC_PROT_ALL)
# stubs de importacion
STUB={}
for l in open(IIFILE):
    m=re.match(r'\d+\s+0x([0-9a-f]+)\s+\S+\s+\S+\s+(\S+)',l)
    if m: STUB[int(m.group(1),16)]=m.group(2)
SKIP={}      # direccion -> nombre (funciones internas a omitir)
DOCS=os.environ.get('PAYBACK_DOCS','/tmp/payback_docs'); os.makedirs(DOCS,exist_ok=True)
files={}; nfile=[100]; log=[]; stats={'calls':{}}; CLOCK=[1700000000*1000000]   # reloj virtual (microsegundos)
def cstr(a):
    if a==0: return '(null)'
    s=b''
    while True:
        c=mu.mem_read(a,1)[0]
        if c==0: return s.decode('latin1')
        s+=bytes([c]); a+=1
def cfmt(fmt,args):
    out='';i=0;ai=0
    while i<len(fmt):
        c=fmt[i]
        if c!='%': out+=c;i+=1;continue
        m=re.match(r'%([-0 ]*)(\d*)(?:\.(\d+))?(l|h)*([sdiuxXcf%])',fmt[i:])
        if not m: out+=c;i+=1;continue
        fl,wd,pr,_,cv=m.groups(); i+=len(m.group(0))
        if cv=='%': out+='%';continue
        v=args[ai]; ai+=1
        if cv=='s': t=cstr(v)
        elif cv in 'di': t=str(v-(1<<32) if v&0x80000000 else v)
        elif cv=='u': t=str(v)
        elif cv in 'xX': t=('%x' if cv=='x' else '%X')%v
        elif cv=='c': t=chr(v&255)
        else: t='?'
        if wd:
            w=int(wd); t=t.ljust(w) if '-' in fl else t.rjust(w,'0' if '0' in fl else ' ')
        out+=t
    return out
def getargs(n):
    regs=[UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3]
    a=[mu.reg_read(r) for r in regs]
    sp=mu.reg_read(UC_ARM_REG_SP)
    for k in range(max(0,n-4)): a.append(struct.unpack('<I',mu.mem_read(sp+4*k,4))[0])
    return a
def hostpath(p):
    return p
TRACEF=open(os.environ['PAYBACK_TRACE'],'w') if os.environ.get('PAYBACK_TRACE') else None
def shim(name):
    a=getargs(8); r0=0
    if TRACEF: TRACEF.write('%s %x %x %x %x %x %x\n'%(name,a[0],a[1],a[2],a[3],mu.reg_read(UC_ARM_REG_SP),mu.reg_read(UC_ARM_REG_LR)))
    stats['calls'][name]=stats['calls'].get(name,0)+1
    if name=='sprintf': s=cfmt(cstr(a[1]),a[2:]); mu.mem_write(a[0],s.encode()+b'\0'); r0=len(s)
    elif name=='snprintf': s=cfmt(cstr(a[2]),a[3:]); mu.mem_write(a[0],s.encode()[:a[1]-1]+b'\0'); r0=len(s)
    elif name=='printf': log.append(cfmt(cstr(a[0]),a[1:]))
    elif name=='fopen':
        p=cstr(a[0]); mode=cstr(a[1])
        if mode[0] in 'wa' or '+' in mode:
            if p.startswith(DOCS+'/'): files[nfile[0]]=open(p,mode.replace('b','')+'b' if 'b' not in mode else mode); r0=nfile[0]; nfile[0]+=1; log.append('fopen(w) '+p)
            else: log.append('fopen(w) DENEGADO '+p); r0=0
        elif os.path.exists(p): files[nfile[0]]=open(p,'rb'); r0=nfile[0]; nfile[0]+=1; log.append('fopen '+p)
        else: log.append('fopen FALLO '+p); r0=0
    elif name=='fread':
        f=files[a[3]]; data=f.read(a[1]*a[2]); mu.mem_write(a[0],data); r0=len(data)//a[1] if a[1] else 0
    elif name=='fclose': files.pop(a[0]).close()
    elif name=='fwrite': r0=a[2] if a[3] in files and files[a[3]].write(bytes(mu.mem_read(a[0],a[1]*a[2]))) is not None else 0
    elif name=='fgets':
        f=files.get(a[2]); ln=f.readline(a[1]-1) if f else b''
        if ln: mu.mem_write(a[0],ln+b'\0'); r0=a[0]
    elif name in ('opendir','readdir','closedir','remove','rename','sync','mkdir'): r0=0
    elif name=='fseek': files[a[0]].seek(a[1] if a[1]<2**31 else a[1]-2**32,a[2])
    elif name=='ftell': r0=files[a[0]].tell()
    elif name=='stat':
        p=cstr(a[0])
        if os.path.exists(p):
            sz=os.path.getsize(p); mu.mem_write(a[1]+60,struct.pack('<Q',sz)); r0=0
        else: r0=0xffffffff
    elif name=='malloc':
        n=(a[0]+15)&~15; r0=heap_ptr[0]; heap_ptr[0]+=n
    elif name=='free': pass
    elif name=='realloc':
        n=(a[1]+15)&~15; r0=heap_ptr[0]; heap_ptr[0]+=n
        if a[0]: mu.mem_write(r0,bytes(mu.mem_read(a[0],min(a[1],n))))
    elif name=='memcpy' or name=='memmove': mu.mem_write(a[0],bytes(mu.mem_read(a[1],a[2]))); r0=a[0]
    elif name=='memset': mu.mem_write(a[0],bytes([a[1]&255])*a[2]); r0=a[0]
    elif name=='strlen': r0=len(cstr(a[0]))
    elif name=='strcmp': x,y=cstr(a[0]),cstr(a[1]); r0=0 if x==y else (1 if x>y else 0xffffffff)
    elif name=='strcpy': mu.mem_write(a[0],cstr(a[1]).encode()+b'\0'); r0=a[0]
    elif name=='time': r0=0
    elif name=='gettimeofday':
        CLOCK[0]+=100; mu.mem_write(a[0],struct.pack('<II',CLOCK[0]//1000000,CLOCK[0]%1000000)); r0=0
    elif name in ('__divsi3','__modsi3','__udivsi3','__umodsi3'):
        def sg(x): return x-(1<<32) if x&0x80000000 else x
        if name.startswith('__u'):
            x,y=a[0],a[1]; r0=(x//y if name=='__udivsi3' else x%y) if y else 0
        else:
            x,y=sg(a[0]),sg(a[1])
            if y==0: r0=0
            else:
                q=abs(x)//abs(y)*(1 if (x<0)==(y<0) else -1)
                r0=q if name=='__divsi3' else x-q*y
    elif name in ('__udivdi3','__umoddi3','__divdi3','__moddi3'):
        x=a[0]|a[1]<<32; y=a[2]|a[3]<<32
        def sg64(v): return v-(1<<64) if v>>63 else v
        if name.startswith('__u'): q=(x//y if name=='__udivdi3' else x%y) if y else 0
        else:
            X,Y=sg64(x),sg64(y)
            if Y==0: q=0
            else:
                qq=abs(X)//abs(Y)*(1 if (X<0)==(Y<0) else -1); q=qq if name=='__divdi3' else X-qq*Y
        q&=(1<<64)-1; r0=q&0xffffffff; mu.reg_write(UC_ARM_REG_R1,q>>32)
    elif name=='srand' or name=='sched_yield' or name=='usleep' or name=='pthread_create' or name=='pthread_join': pass
    elif name=='rand': r0=12345
    elif name=='gmtime': r0=0
    elif name=='statvfs': mu.mem_write(a[1],struct.pack('<IIIIIII',4096,4096,1000000,1000000,1000000,0,0)); r0=0
    else: log.append('IMPORT SIN SHIM: '+name)
    mu.reg_write(UC_ARM_REG_R0,r0&0xffffffff)
def on_code(uc,addr,size,ud):
    if addr in STUB:
        shim(STUB[addr]); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)&~1)
    elif addr in SKIP:
        stats['calls'][SKIP[addr]]=stats['calls'].get(SKIP[addr],0)+1
        uc.reg_write(UC_ARM_REG_R0,0); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)&~1)
mu.hook_add(UC_HOOK_CODE,on_code,None,0x158ac4,0x158e00)   # solo los stubs de importacion
def skip(addr,name):
    SKIP[addr]=name; mu.hook_add(UC_HOOK_CODE,on_code,None,addr,addr)
def call(addr,*args,maxins=0):
    for i,v in enumerate(args[:4]): mu.reg_write([UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3][i],v)
    mu.reg_write(UC_ARM_REG_SP,STK+0x7f0000); mu.reg_write(UC_ARM_REG_LR,RET)
    t=time.time(); mu.emu_start(addr,RET,count=maxins); return time.time()-t
def setup_basedir(path=ROOT):
    mu.mem_write(STR,path.encode()+b'\0'); mu.mem_write(0x30ea44,struct.pack('<I',STR))
    mu.mem_write(STR+0x1000,DOCS.encode()+b'\0')
    v=struct.unpack('<I',mu.mem_read(0x30e2a8,4))[0]; mu.mem_write(v,struct.pack('<I',STR+0x1000))   # directorio de Documents (perfiles/guardados)
