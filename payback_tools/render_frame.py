# Intenta renderizar un fotograma real con el binario original en el emulador (replica el arranque de OrigMain).
import sys, os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
setup_basedir()
def u32(a): return struct.unpack('<I',mu.mem_read(a,4))[0]
def w32(a,v): mu.mem_write(a,struct.pack('<I',v&0xffffffff))
def w16(a,v): mu.mem_write(a,struct.pack('<H',v&0xffff))
for a,n in [(0x72828,'MOD_Stop'),(0x729e4,'MOD_SetVolume'),(0x96028,'MMU_Hack')]: skip(a,n)
ADD=[(0x159ac8,0x313ba0),(0x159ad4,0x313a68),(0x159ae8,0x313b34),(0x159af8,0x313b98),(0x159b08,0x313bbc),(0x159b18,0x313b8c),(0x159b2c,0x313b60)]
steps=[]
def step(name,addr,*args):
    t=time.time()
    try:
        call(addr,*args); r=mu.reg_read(UC_ARM_REG_R0)
        steps.append((name,'OK',r,time.time()-t)); return r
    except UcError as e:
        steps.append((name,'ERROR %s pc=%#x'%(e,mu.reg_read(UC_ARM_REG_PC)),0,time.time()-t)); raise
try:
    for name,pv in ADD: call(0xab334,name,u32(pv))
    steps.append(('LoadAdditional x7','OK',0,0))
    step('HW_Init',0x96030)
    w32(0x3139f0,0x3f0000); w32(0x313a00,0x3f0000)          # yt, xt (camara)
    step('FONT_Init',0x87c60); step('InitObjectList',0xf1e74); step('HDR_Init',0x14e624)
    step('InitTextureRemap',0x80778,u32(u32(0x313b34)))
    w32(0x3139ec,2)                                          # CD_PlaybackMode
    ok=step('InitAll',0xb11d4)
    step('CreateObject',0xf7120,u32(0x30e20c),0,0,0)
    step('InitCubeTextureList',0xd5750)
    w32(0x3139b8,0); w32(0x3139bc,0); w16(u32(0x313a3c),3); w16(0x313a20,2)   # view_rot2/view_rot, global_city
    step('LoadMap(2)',0xda7f4,2,0)
    chunky=0x3ab3ec; w32(0x31399c,chunky)   # _screen_buffers (el juego pinta aqui)
    steps.append(('chunky=%#x'%chunky,'OK',chunky,0))
    for n,a in [('Display_SetChunky',0x74c04),('Effect_SetChunky',0x82848),('Map_SetChunky',0xd6658),('Objects_SetChunky',0xf1dc8)]: step(n,a,chunky)
    step('RenderMap',0xd55a0,0,0)
except UcError: pass
for s in steps: print('%-22s %-45s r0=%#x  %.2fs'%(s[0],s[1],s[2],s[3]))
print('\n'.join(log[-12:])); print({k:v for k,v in stats['calls'].items() if k not in ('fread',)})

# volcado del framebuffer
def u16(a): return struct.unpack('<H',mu.mem_read(a,2))[0]
W,H=u16(0x313a1e),u16(0x313a1c); print('screen_width x height =',W,'x',H)
open('screen_buffers.bin','wb').write(bytes(mu.mem_read(0x3ab3ec,0x300000-0x3ab3ec+0x3ab3ec if False else 0x96000*2)))
if any('ERROR' in s[1] for s in steps):
    print({('r%d'%i):hex(mu.reg_read(UC_ARM_REG_R0+i)) for i in range(13)}, 'lr=%#x'%mu.reg_read(UC_ARM_REG_LR))
