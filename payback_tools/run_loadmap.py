import sys, os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
setup_basedir()
skip(0x72828,'MOD_Stop'); skip(0x729e4,'MOD_SetVolume')
ADD=[(0x159ac8,0x313ba0),(0x159ad4,0x313a68),(0x159ae8,0x313b34),(0x159af8,0x313b98),(0x159b08,0x313bbc),(0x159b18,0x313b8c),(0x159b2c,0x313b60)]
def u32(a): return struct.unpack('<I',mu.mem_read(a,4))[0]
def init():
    for name,pv in ADD: call(0xab334,name,u32(pv))
n=int(sys.argv[1]) if len(sys.argv)>1 else 0
try:
    t0=time.time(); init(); print('LoadAdditional x7 OK %.2fs'%(time.time()-t0))
    for name,pv in ADD: 
        p=u32(u32(pv)); print('  %-22s -> %#x  (long=%d)'%(cstr(name),p,u32(p-4) if False else 0))
    dt=call(0xda7f4,n,0)
    print('LoadMap(%d) OK en %.2fs'%(n,dt))
except UcError as e:
    print('ERROR',e,'pc=%#x lr=%#x'%(mu.reg_read(UC_ARM_REG_PC),mu.reg_read(UC_ARM_REG_LR)))
print('\n'.join(log)); print(stats['calls'])
