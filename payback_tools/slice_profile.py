# Corta la ejecucion en rodajas de N instrucciones, mide el tiempo de pared de cada una y atribuye la rodaja a la funcion donde termina.
import sys, os, bisect, collections; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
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
st={'f':0}
def on_draw(uc,addr,size,ud):
    st['f']+=1; CLOCK[0]+=16667
    uc.reg_write(UC_ARM_REG_R0,0); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)&~1)
mu.hook_add(UC_HOOK_CODE,on_draw,None,0x2630,0x2630)
mu.reg_write(UC_ARM_REG_SP,STK+0x7f0000); mu.reg_write(UC_ARM_REG_LR,RET)
N=200000; pc=0xd16f0; tt=collections.Counter(); ni=collections.Counter(); rows=[]
while st['f']<90:
    t=time.time(); mu.emu_start(pc,RET,count=N); dt=time.time()-t
    pc=mu.reg_read(UC_ARM_REG_PC)
    if st['f']>=60:
        f=fn(pc); tt[f]+=dt; ni[f]+=N; rows.append(dt)
tot=sum(tt.values()); n=sum(ni.values())
print('rodajas %d x %d instr; MIPS global %.0f'%(len(rows),N,n/tot/1e6))
for f,t in tt.most_common(12): print('%5.1f%% del tiempo  %6.1f MIPS  %s'%(100*t/tot,ni[f]/t/1e6,f))
