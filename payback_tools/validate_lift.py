# Validacion diferencial: ejecuta el juego real en el emulador (menus -> Story -> nivel 1), captura la memoria
# antes y despues de cada llamada a unas rutinas ensamblador, y la compara con la version en C generada por arm2c.py.
# Uso: python3 validate_lift.py            (valida todas las rutinas de SPECS)
import sys, os, ctypes, time; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
import numpy as np
HERE=os.path.dirname(os.path.abspath(__file__))
# (simbolo C, biblioteca, direccion de entrada, direccion del 'pop {..,pc}' de salida)
# 5o campo: condicion que debe cumplirse al llegar a la direccion de salida (el 'pop' esta predicado en las rutinas Tmap)
SPECS=[('hdr_to16bit','libhdr.so',0x6efb8,0x6fbb8,None),
       ('hdr_strongblur','libsb.so',0x70694,0x71490,None),
       ('tmap_full_noclip','libtmap.so',0x31cb8,0x31e18,'le')]
ONLY=os.environ.get('ONLY')
if ONLY: SPECS=[sp for sp in SPECS if sp[0] in ONLY.split(',')]
class Ctx(ctypes.Structure): _fields_=[('mem',ctypes.c_void_p),('stk',ctypes.c_void_p),('stk_lo',ctypes.c_uint32),('stk_sz',ctypes.c_uint32)]
setup_basedir()
for a,n in [(0x72828,'MOD_Stop'),(0x729e4,'MOD_SetVolume'),(0x96028,'MMU_Hack'),(0x1fb28,'AMV_Stream_Open'),(0x1f598,'AMA_Open')]: skip(a,n)
def u32(a): return struct.unpack('<I',mu.mem_read(a,4))[0]
def w32(a,v): mu.mem_write(a,struct.pack('<I',v&0xffffffff))
TAPS=[(100,6,240,102),(135,6,240,120),(170,6,240,220)]
MAIN_LO,MAIN_HI=0x1000,0x1c3b000
START=int(os.environ.get('START','226')); NCALLS=int(os.environ.get('NCALLS','3')); STOPF=int(os.environ.get('STOPF','234'))
st={'f':0}
def touch(down,x=0,y=0):
    ax,ay=u32(0x3143f4),u32(0x3143f8)
    if down: w32(ax,x); w32(ay,y); mu.mem_write(0x3143cd,b'\x01'); w32(0x3143d4,1); w32(0x3143e4,1); w32(0x3143ec,x); w32(0x3143e8,y); w32(0x3143e0,1)
    else: mu.mem_write(0x3143cd,b'\x00'); w32(0x3143d4,0); w32(0x3143e0,0)
def on_draw(uc,addr,size,ud):
    st['f']+=1; f=st['f']; CLOCK[0]+=16667
    for (f0,dur,x,y) in TAPS:
        if f==f0: touch(True,x,y)
        if f==f0+dur: touch(False)
    uc.reg_write(UC_ARM_REG_R0,0); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)&~1)
    if st['f']>=STOPF: uc.emu_stop()
mu.hook_add(UC_HOOK_CODE,on_draw,None,0x2630,0x2630)
data={}
def make_hooks(name,entry,exit_,cond):
    D=data[name]={'cur':None,'res':[],'cbf':{}}
    def on_entry(uc,addr,size,ud):
        D['cbf'][st['f']]=D['cbf'].get(st['f'],0)+1
        if st['f']<START or len(D['res'])>=NCALLS or D['cur'] is not None: return
        regs=[uc.reg_read(r) for r in (UC_ARM_REG_R0,UC_ARM_REG_R1,UC_ARM_REG_R2,UC_ARM_REG_R3,UC_ARM_REG_SP,UC_ARM_REG_LR)]
        D['cur']={'regs':regs,'mem':bytes(uc.mem_read(MAIN_LO,MAIN_HI-MAIN_LO)),'stk':bytes(uc.mem_read(regs[4]-0x1000,0x2000)),'t':time.time()}
    def on_exit(uc,addr,size,ud):
        c=D['cur']
        if c is None: return
        if cond=='le':
            cp=uc.reg_read(UC_ARM_REG_CPSR); Nf,Zf,Vf=(cp>>31)&1,(cp>>30)&1,(cp>>28)&1
            if not (Zf or Nf!=Vf): return
        c['dt_emu']=time.time()-c['t']; c['after']=bytes(uc.mem_read(MAIN_LO,MAIN_HI-MAIN_LO)); D['res'].append(c); D['cur']=None
    mu.hook_add(UC_HOOK_CODE,on_entry,None,entry,entry)
    mu.hook_add(UC_HOOK_CODE,on_exit,None,exit_,exit_)
for name,lib,e,x,cd in SPECS: make_hooks(name,e,x,cd)
mu.mem_write(0x30e9ec,struct.pack('<I',0))
mu.reg_write(UC_ARM_REG_SP,STK+0x7f0000); mu.reg_write(UC_ARM_REG_LR,RET)
mu.emu_start(0xd16f0,RET,timeout=280*1000000)
print('fotograma final',st['f'])
ok_all=True
for name,libname,e,x,cd in SPECS:
    D=data[name]; lib=ctypes.CDLL(os.path.join(HERE,'lifted',libname)); fn=getattr(lib,name)
    fn.argtypes=[ctypes.POINTER(Ctx)]+[ctypes.c_uint32]*6
    print('\n== %s  (llamadas por fotograma: %s)'%(name,{k:v for k,v in sorted(D['cbf'].items()) if k>=START-1}))
    if not D['res']: print('   NO SE CAPTURO NINGUNA LLAMADA'); ok_all=False; continue
    for k,c in enumerate(D['res']):
        r0,r1,r2,r3,sp,lr=c['regs']
        mem=(ctypes.c_ubyte*MAIN_HI)(); ctypes.memmove(ctypes.addressof(mem)+MAIN_LO,c['mem'],len(c['mem']))
        stk=(ctypes.c_ubyte*0x2000)(); ctypes.memmove(ctypes.addressof(stk),c['stk'],0x2000)
        ctx=Ctx(ctypes.addressof(mem),ctypes.addressof(stk),sp-0x1000,0x2000)
        fn(ctypes.byref(ctx),r0,r1,r2,r3,sp,lr)
        mine=np.frombuffer(bytes(mem[MAIN_LO:MAIN_HI]),dtype=np.uint8); ref=np.frombuffer(c['after'],dtype=np.uint8); before=np.frombuffer(c['mem'],dtype=np.uint8)
        diff=np.nonzero(mine!=ref)[0]; changed=np.nonzero(before!=ref)[0]
        t=time.time(); N=50
        for _ in range(N): fn(ctypes.byref(ctx),r0,r1,r2,r3,sp,lr)
        dt_nat=(time.time()-t)/N; ok=len(diff)==0; ok_all&=ok
        print('   llamada %d: r0=%#x r1=%#x r2=%#x r3=%#x | el original modifica %d bytes | diferencias con mi C: %d  %s'%(k,r0,r1,r2,r3,len(changed),len(diff),'IDENTICO' if ok else 'DIFIERE'))
        print('              tiempo: emulador %.1f ms | C nativo %.3f ms (x%.0f)'%(c['dt_emu']*1e3,dt_nat*1e3,c['dt_emu']/dt_nat))
        if not ok: print('   primeras diferencias en',[hex(int(i)+MAIN_LO) for i in diff[:6]])
print('\nRESULTADO:','TODAS LAS LLAMADAS IDENTICAS BIT A BIT' if ok_all else 'HAY DIFERENCIAS O FALTAN LLAMADAS')
