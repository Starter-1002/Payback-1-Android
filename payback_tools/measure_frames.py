# Mide instrucciones ARM por fotograma del menu y el tiempo de pared sin hooks por instruccion.
import sys, os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
setup_basedir()
for a,n in [(0x72828,'MOD_Stop'),(0x729e4,'MOD_SetVolume'),(0x96028,'MMU_Hack')]: skip(a,n)
A,B,END=60,70,90
st={'f':0,'t':[],'ins':0,'on':False}
def blk(uc,addr,size,ud): st['ins']+=size//4
hb=[None]
def on_draw(uc,addr,size,ud):
    st['f']+=1; CLOCK[0]+=16667; st['t'].append(time.time())
    if st['f']==A: uc.ctl_flush_tb(); hb[0]=uc.hook_add(UC_HOOK_BLOCK,blk)
    if st['f']==B: uc.hook_del(hb[0]); hb[0]=None
    uc.reg_write(UC_ARM_REG_R0,0); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)&~1)
    if st['f']>=END: uc.emu_stop()
mu.hook_add(UC_HOOK_CODE,on_draw,None,0x2630,0x2630)
mu.reg_write(UC_ARM_REG_SP,STK+0x7f0000); mu.reg_write(UC_ARM_REG_LR,RET)
mu.emu_start(0xd16f0,RET,timeout=280*1000000)
ts=st['t']; dts=[ts[i]-ts[i-1] for i in range(1,len(ts))]
per=st['ins']/(B-A)
w=sorted(dts[B:END-1]); med=w[len(w)//2]       # fotogramas SIN hook (B..END)
print('instrucciones por fotograma (media de %d): %.2f M'%(B-A,per/1e6))
print('tiempo de pared por fotograma sin hook: mediana %.4f s (min %.4f, max %.4f)'%(med,w[0],w[-1]))
print('=> velocidad efectiva del emulador en este codigo: %.0f MIPS'%(per/med/1e6))
print('presupuesto a 30 fps en un ARM1176 a 412 MHz (IPC ~0.7): %.1f M instr/fotograma'%(412e6*0.7/30/1e6))
