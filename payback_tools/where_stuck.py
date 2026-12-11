# Muestrea en que funcion esta el juego tras unos fotogramas (rodajas de N instrucciones) para ver si hay un bucle de espera.
import sys, os, bisect, collections; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
setup_basedir()
for a,n in [(0x72828,'MOD_Stop'),(0x729e4,'MOD_SetVolume'),(0x96028,'MMU_Hack')]: skip(a,n)
syms=[]
for l in open('syms.txt'):
    p=l.split()
    if len(p)==3:
        try: syms.append((int(p[0],16),p[2]))
        except: pass
syms.sort(); AD=[a for a,_ in syms]
def fn(a): i=bisect.bisect_right(AD,a)-1; return syms[i][1] if i>=0 else '?'
st={'f':0}
def on_draw(uc,addr,size,ud):
    st['f']+=1; CLOCK[0]+=16667
    uc.reg_write(UC_ARM_REG_R0,0); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)&~1)
mu.hook_add(UC_HOOK_CODE,on_draw,None,0x2630,0x2630)
mu.mem_write(0x30e9ec,struct.pack('<I',0))
mu.reg_write(UC_ARM_REG_SP,STK+0x7f0000); mu.reg_write(UC_ARM_REG_LR,RET)
N=2000000; pc=0xd16f0; samples=collections.Counter(); T0=time.time(); k=0
while time.time()-T0<float(sys.argv[1]) :
    mu.emu_start(pc,RET,count=N); pc=mu.reg_read(UC_ARM_REG_PC); k+=1
    if st['f']>=11: samples[fn(pc)]+=1
print('rodajas',k,'frames',st['f']); 
for f,c in samples.most_common(8): print(c,f)
print({k:v for k,v in stats['calls'].items() if k!='fread'})
