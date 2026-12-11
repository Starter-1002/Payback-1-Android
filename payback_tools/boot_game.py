# Arranca OrigMain (el bucle real del juego) en el emulador y captura fotogramas del framebuffer.
import sys, os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
import numpy as np
from PIL import Image
setup_basedir()
for a,n in [(0x72828,'MOD_Stop'),(0x729e4,'MOD_SetVolume'),(0x96028,'MMU_Hack')]: skip(a,n)
NF=int(sys.argv[1]) if len(sys.argv)>1 else 3
SAVE=set(range(1,NF+1,max(1,NF//8)))|{NF}
state={'frames':0,'t':[],'ins':0}
PAL=None
def pal():
    global PAL
    if PAL is None:
        pv=struct.unpack_from('<771I',d,0x285fa4-0x1000+4)
        PAL=np.array([[pv[3*i+k]>>24 for k in range(3)] for i in range(256)],dtype=np.uint8)
    return PAL
def on_drawview(uc,addr,size,ud):
    state['frames']+=1; CLOCK[0]+=16667
    n=state['frames']
    if n in SAVE:
        a=np.frombuffer(bytes(uc.mem_read(0x3ab3ec,480*320*2)),dtype='<u2').reshape(320,480)
        np.save('frame_%03d.npy'%n,a)
        rgb=np.stack([((a>>10)&31)*255//31,((a>>5)&31)*255//31,(a&31)*255//31],-1).astype(np.uint8)   # RGB555
        Image.fromarray(rgb).save('frame_%03d.png'%n)
    state['t'].append(time.time())
    uc.reg_write(UC_ARM_REG_R0,0); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)&~1)
    if state['frames']>=NF: uc.emu_stop()
mu.hook_add(UC_HOOK_CODE,on_drawview,None,0x2630,0x2630)
mu.mem_write(0x30e9ec,struct.pack('<I',0))     # terminate_request = 0
mu.reg_write(UC_ARM_REG_SP,STK+0x7f0000); mu.reg_write(UC_ARM_REG_LR,RET)
t0=time.time()
try:
    mu.emu_start(0xd16f0,RET,timeout=240*1000000)
except UcError as e:
    print('ERROR',e,'pc=%#x lr=%#x'%(mu.reg_read(UC_ARM_REG_PC),mu.reg_read(UC_ARM_REG_LR)))
    print({('r%d'%i):hex(mu.reg_read(UC_ARM_REG_R0+i)) for i in range(13)})
dt=time.time()-t0
print('frames capturados:',state['frames'],' tiempo total %.1fs'%dt)
print('\n'.join(log[-15:])); print(stats['calls'])

ts=state['t']
if len(ts)>3:
    dts=[ts[i]-ts[i-1] for i in range(1,len(ts))]
    print('tiempo por fotograma (s): min %.4f  mediana %.4f  max %.4f'%(min(dts),sorted(dts)[len(dts)//2],max(dts)))
