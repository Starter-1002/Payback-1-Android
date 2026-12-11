# Perfil por funcion (instrucciones ARM ejecutadas) durante unos fotogramas del menu.
import sys, os, re, bisect, collections; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
from capstone import *
setup_basedir()
for a,n in [(0x72828,'MOD_Stop'),(0x729e4,'MOD_SetVolume'),(0x96028,'MMU_Hack')]: skip(a,n)
syms=[]
for l in open(os.environ.get('PAYBACK_SYMS','syms.txt')):
    p=l.split()
    if len(p)==3:
        try: syms.append((int(p[0],16),p[2]))
        except: pass
syms.sort(); AD=[a for a,_ in syms]
def fn(a): i=bisect.bisect_right(AD,a)-1; return syms[i][1] if i>=0 else '?'
md=Cs(CS_ARCH_ARM,CS_MODE_ARM); cache={}
def blkinfo(addr,size):
    k=(addr,size)
    if k not in cache:
        n=0
        for i in md.disasm(d[addr-0x1000:addr-0x1000+size],addr):
            m=i.mnemonic
            if m.startswith(('v','f')) and not m.startswith(('vm' if False else 'zzz')): n+=1 if m[0]=='v' else 0
        cache[k]=(fn(addr),size//4,n)
    return cache[k]
A,B=60,66
cnt=collections.Counter(); vfp=collections.Counter(); st={'f':0,'h':None}
def blk(uc,addr,size,ud):
    f,n,v=blkinfo(addr,size); cnt[f]+=n; vfp[f]+=v
def on_draw(uc,addr,size,ud):
    st['f']+=1; CLOCK[0]+=16667
    if st['f']==A: uc.ctl_flush_tb(); st['h']=uc.hook_add(UC_HOOK_BLOCK,blk)
    if st['f']==B: uc.hook_del(st['h']); uc.emu_stop()
    uc.reg_write(UC_ARM_REG_R0,0); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)&~1)
mu.hook_add(UC_HOOK_CODE,on_draw,None,0x2630,0x2630)
mu.reg_write(UC_ARM_REG_SP,STK+0x7f0000); mu.reg_write(UC_ARM_REG_LR,RET)
mu.emu_start(0xd16f0,RET,timeout=280*1000000)
tot=sum(cnt.values()); print('total instrucciones en %d fotogramas: %.2f M  (%.2f M/fotograma)'%(B-A,tot/1e6,tot/(B-A)/1e6))
print('instrucciones VFP-like ejecutadas:',sum(vfp.values()))
for f,c in cnt.most_common(14): print('%6.2f%%  %9d  vfp=%-8d %s'%(100*c/tot,c,vfp[f],f))
