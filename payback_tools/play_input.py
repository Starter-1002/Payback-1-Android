# Ejecuta el juego real e inyecta toques en las variables que rellena -[Display touchesBegan:...].
import sys, os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
import numpy as np
from PIL import Image
setup_basedir()
for a,n in [(0x72828,'MOD_Stop'),(0x729e4,'MOD_SetVolume'),(0x96028,'MMU_Hack'),(0x1fb28,'AMV_Stream_Open'),(0x1f598,'AMA_Open')]: skip(a,n)   # sin video ni audio (los hilos de streaming no se ejecutan)
def u32(a): return struct.unpack('<I',mu.mem_read(a,4))[0]
def w32(a,v): mu.mem_write(a,struct.pack('<I',v&0xffffffff))
def png(n,path):
    a=np.frombuffer(bytes(mu.mem_read(0x3ab3ec,480*320*2)),dtype='<u2').reshape(320,480)
    rgb=np.stack([((a>>10)&31)*255//31,((a>>5)&31)*255//31,(a&31)*255//31],-1).astype(np.uint8)
    Image.fromarray(rgb).save(path); return a
# plan de entrada: lista de (fotograma_inicio, duracion, x, y)
TAPS=[tuple(int(v) for v in t.split(',')) for t in (sys.argv[2].split(';') if len(sys.argv)>2 else ['100,6,240,212'])]
NF=int(sys.argv[1]) if len(sys.argv)>1 else 160
SAVE=set(int(x) for x in os.environ.get('SAVE','').split(',') if x)|{NF}
st={'f':0,'t':[]}
import bisect, collections
from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM
_syms=[]
for _l in open('syms.txt'):
    _p=_l.split()
    if len(_p)==3:
        try: _syms.append((int(_p[0],16),_p[2]))
        except: pass
_syms.sort(); _AD=[a for a,_ in _syms]
def _fn(a): i=bisect.bisect_right(_AD,a)-1; return _syms[i][1] if i>=0 else '?'
PROF=tuple(int(x) for x in os.environ.get('PROF','0,0').split(','))
pcount=collections.Counter(); phook=[None]
def _blk(uc,addr,size,ud): pcount[_fn(addr)]+=size//4
def touch(down,x=0,y=0):
    ax,ay=u32(0x3143f4),u32(0x3143f8)
    if down:
        w32(ax,x); w32(ay,y); mu.mem_write(0x3143cd,b'\x01'); w32(0x3143d4,1); w32(0x3143e4,1)
        w32(0x3143ec,x); w32(0x3143e8,y); w32(0x3143e0,1)
    else:
        mu.mem_write(0x3143cd,b'\x00'); w32(0x3143d4,0); w32(0x3143e0,0)
def on_draw(uc,addr,size,ud):
    st['f']+=1; f=st['f']; CLOCK[0]+=16667; st['t'].append(time.time())
    for (f0,dur,x,y) in TAPS:
        if f==f0: touch(True,x,y)
        if f==f0+dur: touch(False)
    if f%10==0: open('/tmp/prog.txt','a').write('f=%d t=%.1f\n'%(f,time.time()-T0))
    if PROF[0] and f==PROF[0]: uc.ctl_flush_tb(); phook[0]=uc.hook_add(UC_HOOK_BLOCK,_blk)
    if PROF[0] and f==PROF[1] and phook[0] is not None: uc.hook_del(phook[0]); phook[0]=None; st['pe']=time.time()
    if f in SAVE: png(f,'play_%03d.png'%f)
    uc.reg_write(UC_ARM_REG_R0,0); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)&~1)
    if f>=NF: uc.emu_stop()
mu.hook_add(UC_HOOK_CODE,on_draw,None,0x2630,0x2630)
mu.mem_write(0x30e9ec,struct.pack('<I',0))     # igual que boot_game.py
mu.reg_write(UC_ARM_REG_SP,STK+0x7f0000); mu.reg_write(UC_ARM_REG_LR,RET)
t0=time.time(); T0=t0
try: mu.emu_start(0xd16f0,RET,timeout=280*1000000)
except UcError as e: print('ERROR',e,'pc=%#x lr=%#x'%(mu.reg_read(UC_ARM_REG_PC),mu.reg_read(UC_ARM_REG_LR)))
print('frames',st['f'],'tiempo %.1fs'%(time.time()-t0))
ts=st['t']; print('seg/fotograma cada 10:',' '.join('%d:%.2f'%(i,ts[i]-ts[i-1]) for i in range(10,len(ts),10))); print('\n'.join(log[-8:])); print({k:v for k,v in stats['calls'].items() if k not in('fread',)})

if PROF[0]:
    tot=sum(pcount.values()); n=PROF[1]-PROF[0]
    print('PERFIL fotogramas %d-%d: %.2f M instr totales, %.2f M por fotograma'%(PROF[0],PROF[1],tot/1e6,tot/n/1e6))
    for fn_,c in pcount.most_common(16): print('%6.2f%%  %8d  %s'%(100*c/tot,c,fn_))
    ts=st['t']; w=sorted(ts[i]-ts[i-1] for i in range(PROF[1]+1,len(ts))); print('tiempo de pared por fotograma de partida (sin hook): mediana %.3f s'%w[len(w)//2] if w else '')
