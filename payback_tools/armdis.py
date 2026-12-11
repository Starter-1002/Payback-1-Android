import sys, re, struct, bisect
from capstone import *
from capstone.arm import *
import os
BIN=os.environ.get('PAYBACK_ROOT','/tmp/ipa/Payload/Payback.app')+'/Payback'
d=open(BIN,'rb').read()
BASE=0x2000; OFF=0x1000
def rd32(a):
    if 0x2000<=a<0x2000+0x156ac4+0x2000000: 
        # file mapping: text/const via paddr = a-0x1000 up to 0x30d000; data seg paddr 0x30d000 for vaddr 0x30e000
        if a<0x30e000: return struct.unpack_from('<I',d,a-0x1000)[0]
        if a<0x316000: return struct.unpack_from('<I',d,a-0x1000)[0]
    return None
syms=[]
for l in open(os.environ.get('PAYBACK_SYMS','syms.txt')):
    p=l.split()
    if len(p)>=3: 
        try: syms.append((int(p[0],16),p[2]))
        except: pass
import re as _re
STUB={}
for l in open(os.environ.get('PAYBACK_II','ii.txt')):
    m=_re.match(r'\d+\s+0x([0-9a-f]+)\s+\S+\s+\S+\s+(\S+)',l)
    if m: STUB[int(m.group(1),16)]=m.group(2)
syms.sort(); A=[a for a,_ in syms]
def nm(a):
    if a in STUB: return 'imp.'+STUB[a]
    i=bisect.bisect_right(A,a)-1
    if i>=0 and a-syms[i][0]<0x400: 
        o=a-syms[i][0]; return syms[i][1]+('+%#x'%o if o else '')
    return None
md=Cs(CS_ARCH_ARM,CS_MODE_ARM); md.detail=True; md.skipdata=True
def dis(lo,hi):
    for i in md.disasm(d[lo-OFF:hi-OFF],lo):
        s=nm(i.address)
        extra=''
        if i.mnemonic.startswith('ldr') and len(i.operands)>=2 and i.operands[1].type==ARM_OP_MEM:
            m=i.operands[1].mem
            if m.base==ARM_REG_PC and m.index==0:
                ea=i.address+8+m.disp; v=rd32(ea)
                if v is not None:
                    extra='   ; =%#x'%v
                    n=nm(v) if v>=0x2000 else None
                    if n: extra+=' '+n
        if i.mnemonic.startswith(('bl','b')) and i.operands and i.operands[0].type==ARM_OP_IMM and i.mnemonic[0]=='b':
            n=nm(i.operands[0].imm); extra='   ; -> '+(n or hex(i.operands[0].imm))
        print('%x  %-6s %s%s'%(i.address,i.mnemonic,i.op_str,extra))
if __name__=='__main__':
    dis(int(sys.argv[1],16),int(sys.argv[2],16))
