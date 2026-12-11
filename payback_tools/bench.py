import sys, os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'run_loadmap.py')).read().split("n=int(sys.argv")[0])
init(); call(0xda7f4,0,0)
cnt=[0]
def blk(uc,addr,size,ud): cnt[0]+=size//4
mu.ctl_flush_tb(); h=mu.hook_add(UC_HOOK_BLOCK,blk)
call(0xda1f4); n_ins=cnt[0]; mu.hook_del(h)
print('instrucciones de ReadMapLighting: %d'%n_ins)
t=time.time()
R=30
for _ in range(R): call(0xda1f4)
dt=time.time()-t
print('x%d en %.2fs -> %.0f MIPS (x86 del sandbox, Unicorn/TCG JIT)'%(R,dt,n_ins*R/dt/1e6))
