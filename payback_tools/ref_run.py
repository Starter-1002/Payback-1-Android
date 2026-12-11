# Referencia para comparar con el motor nativo: mismo flujo en Unicorn, con traza de llamadas al sistema y fotogramas en bruto.
# Uso: PAYBACK_TRACE=ref.trace PAYBACK_STK=0x3f000000 python3 ref_run.py FRAMES "taps" "guardar" [skip-media] [salida]
import sys, os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
setup_basedir()
NF=int(sys.argv[1]) if len(sys.argv)>1 else 40
TAPS=[tuple(int(v) for v in t.split(',')) for t in sys.argv[2].split(';')] if len(sys.argv)>2 and sys.argv[2] else []
SAVE=set(int(x) for x in sys.argv[3].split(',')) if len(sys.argv)>3 and sys.argv[3] else set()
SKIPMEDIA=len(sys.argv)>4 and sys.argv[4]=='1'
OUT=sys.argv[5] if len(sys.argv)>5 else '.'
os.makedirs(OUT,exist_ok=True)
sk=[(0x72828,'MOD_Stop'),(0x729e4,'MOD_SetVolume'),(0x96028,'MMU_Hack')]
if SKIPMEDIA: sk+=[(0x1fb28,'AMV_Stream_Open'),(0x1f598,'AMA_Open')]
for a,n in sk: skip(a,n)
def u32(a): return struct.unpack('<I',mu.mem_read(a,4))[0]
def w32(a,v): mu.mem_write(a,struct.pack('<I',v&0xffffffff))
def touch(down,x=0,y=0):
    ax,ay=u32(0x3143f4),u32(0x3143f8)
    if down: w32(ax,x); w32(ay,y); mu.mem_write(0x3143cd,b'\x01'); w32(0x3143d4,1); w32(0x3143e4,1); w32(0x3143ec,x); w32(0x3143e8,y); w32(0x3143e0,1)
    else: mu.mem_write(0x3143cd,b'\x00'); w32(0x3143d4,0); w32(0x3143e0,0)
st={'f':0}
def on_draw(uc,addr,size,ud):
    st['f']+=1; f=st['f']; CLOCK[0]+=16667
    for (f0,dur,x,y) in TAPS:
        if f==f0: touch(True,x,y)
        if f==f0+dur: touch(False)
    if f in SAVE or f==NF: open('%s/frame_%03d.raw'%(OUT,f),'wb').write(bytes(uc.mem_read(0x3ab3ec,480*320*2)))
    uc.reg_write(UC_ARM_REG_R0,0); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)&~1)
    if f>=NF: uc.emu_stop()
mu.hook_add(UC_HOOK_CODE,on_draw,None,0x2630,0x2630)
mu.mem_write(0x30e9ec,struct.pack('<I',0))
mu.reg_write(UC_ARM_REG_SP,STK+0x7f0000); mu.reg_write(UC_ARM_REG_LR,RET)
t0=time.time(); mu.emu_start(0xd16f0,RET,timeout=280*1000000)
print('referencia: %d fotogramas en %.1f s'%(st['f'],time.time()-t0))
if TRACEF: TRACEF.close()
