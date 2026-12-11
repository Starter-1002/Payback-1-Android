# Perfil por TIEMPO real en partida: rodajas de N instrucciones, cada una atribuida a la funcion donde termina.
import sys, os, bisect, collections; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
setup_basedir()
for a,n in [(0x72828,'MOD_Stop'),(0x729e4,'MOD_SetVolume'),(0x96028,'MMU_Hack'),(0x1fb28,'AMV_Stream_Open'),(0x1f598,'AMA_Open')]: skip(a,n)
syms=[]
for l in open('syms.txt'):
    p=l.split()
    if len(p)==3:
        try: syms.append((int(p[0],16),p[2]))
        except: pass
syms.sort(); AD=[a for a,_ in syms]
def fn(a): i=bisect.bisect_right(AD,a)-1; return syms[i][1] if i>=0 else '?'
def u32(a): return struct.unpack('<I',mu.mem_read(a,4))[0]
def w32(a,v): mu.mem_write(a,struct.pack('<I',v&0xffffffff))
TAPS=[(100,6,240,102),(135,6,240,120),(170,6,240,220)]
A,B=int(os.environ.get('A','232')),int(os.environ.get('B','262'))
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
mu.hook_add(UC_HOOK_CODE,on_draw,None,0x2630,0x2630)
mu.mem_write(0x30e9ec,struct.pack('<I',0))
mu.reg_write(UC_ARM_REG_SP,STK+0x7f0000); mu.reg_write(UC_ARM_REG_LR,RET)
N=100000; pc=0xd16f0; tt=collections.Counter(); ni=collections.Counter(); T0=time.time(); f_start=None
while st['f']<B:
    t=time.time(); mu.emu_start(pc,RET,count=N); dt=time.time()-t; pc=mu.reg_read(UC_ARM_REG_PC)
    if st['f']>=A:
        f=fn(pc); tt[f]+=dt; ni[f]+=N
tot=sum(tt.values()); n=sum(ni.values())
print('fotogramas %d-%d: %.1f s de pared, %.2f M instr (%.0f MIPS)'%(A,B,tot,n/1e6,n/tot/1e6))
for f,t in tt.most_common(14): print('%5.1f%% del tiempo  %6.1f MIPS  %s'%(100*t/tot,ni[f]/t/1e6,f))
