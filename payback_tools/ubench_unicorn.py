import struct, time, sys
from unicorn import *
from unicorn.arm_const import *
words=[0xe4902004,0xe4812004,0xe2533001,0x1afffffb,0]
def run(name,datasplit=True,prot_data=UC_PROT_READ|UC_PROT_WRITE,tlb=None,small=False):
    mu=Uc(UC_ARCH_ARM,UC_MODE_ARM); mu.ctl_set_cpu_model(UC_CPU_ARM_1176)
    if tlb: mu.ctl_set_tlb_mode(tlb)
    if datasplit:
        mu.mem_map(0x10000,0x1000,UC_PROT_ALL); mu.mem_map(0x400000,0x2000000,prot_data)
    else: mu.mem_map(0x10000,0x2010000,UC_PROT_ALL)
    mu.mem_write(0x10000,b''.join(struct.pack('<I',w) for w in words))
    I=1_000_000 if small else 3_000_000
    t=time.time()
    for _ in range(6):
        mu.reg_write(UC_ARM_REG_R0,0x400000); mu.reg_write(UC_ARM_REG_R1,0x800000); mu.reg_write(UC_ARM_REG_R3,I)
        mu.emu_start(0x10000,0x10000+4*len(words))
    print('%-46s %6.0f MIPS'%(name,6*I*4/(time.time()-t)/1e6))
run('una region RWX (como mi harness)',datasplit=False)
run('codigo RWX aparte + datos RW sin EXEC')
run('codigo RWX aparte + datos RWX',prot_data=UC_PROT_ALL)
run('codigo + datos RW, TLB virtual',tlb=UC_TLB_VIRTUAL)
run('codigo + datos RW, TLB cpu',tlb=UC_TLB_CPU)
