import sys, os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
setup_basedir()
for a,n in [(0x72828,'MOD_Stop'),(0x729e4,'MOD_SetVolume'),(0x96028,'MMU_Hack')]: skip(a,n)
st={'f':0,'t':[]}
def on_draw(uc,addr,size,ud):
    st['f']+=1; CLOCK[0]+=16667; st['t'].append(time.time())
    uc.reg_write(UC_ARM_REG_R0,0); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)&~1)
    if st['f']>=100: uc.emu_stop()
mu.hook_add(UC_HOOK_CODE,on_draw,None,0x2630,0x2630)
mu.reg_write(UC_ARM_REG_SP,STK+0x7f0000); mu.reg_write(UC_ARM_REG_LR,RET)
mu.emu_start(0xd16f0,RET,timeout=280*1000000)
t=st['t']; w=sorted(t[i]-t[i-1] for i in range(61,100))
print('mediana fotograma %.4f s  (min %.4f)  => %.0f MIPS con 3.5 M instr/fotograma'%(w[len(w)//2],w[0],3.5/w[len(w)//2]))
