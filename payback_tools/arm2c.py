# arm2c.py - traductor 1:1 de rutinas hoja ARMv6 (modo ARM) del binario de Payback a C.
# Cada instruccion ARM se convierte en una sentencia C; las ramas en 'goto'. El resultado es identico bit a bit
# al original (se valida contra el emulador) y se ejecuta a velocidad nativa.
# Subconjunto soportado: add/sub/and/orr/eor/bic/rsb/mov/mvn (+ variantes S), cmp/cmn/tst/teq, lsl/lsr/asr, mul/mla, ejecucion condicional,
# ldr/ldrb/ldrh/ldrsb/ldrsh/str/strb/strh (offset, registro con desplazamiento, post-indexado, writeback), ldm/stm, push/pop, pld, b<cond>, bx lr.
# Limitaciones: no soporta 'bl' (llamadas), adc/sbc, desplazamientos por registro ni el carry exacto de las operaciones logicas con S.
import re, struct, sys, os
from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM

ALIAS={'sb':'r9','sl':'r10','fp':'r11','ip':'r12','sp':'sp','lr':'lr','pc':'pc'}
RNUM={**{'r%d'%i:i for i in range(13)},'sp':13,'lr':14,'pc':15}
def reg(s):
    s=s.strip(); return ALIAS.get(s,s)
def num(s):
    s=s.strip().lstrip('#'); return int(s,0)

def op2(s):
    """'r3' | '#5' | 'r3, lsl #2' -> expresion C (uint32_t)"""
    p=[x.strip() for x in s.split(',')]
    if len(p)==1:
        return '(uint32_t)%d'%num(p[0]) if p[0].startswith('#') else reg(p[0])
    m=re.match(r'(lsl|lsr|asr|ror) #(\w+)$',p[1]); assert m,'op2 no soportado: '+s
    r,n=reg(p[0]),num(m.group(2))
    return {'lsl':'(%s<<%d)','lsr':'(%s>>%d)','asr':'((uint32_t)((int32_t)%s>>%d))','ror':'((%s>>%d)|(%s<<%d))'}[m.group(1)]%((r,n) if m.group(1)!='ror' else (r,n,r,32-n))

COND={'eq':'Z','ne':'!Z','cs':'C','hs':'C','cc':'!C','lo':'!C','mi':'N','pl':'!N','vs':'V','vc':'!V',
      'hi':'(C&&!Z)','ls':'(!C||Z)','ge':'(N==V)','lt':'(N!=V)','gt':'(!Z&&N==V)','le':'(Z||N!=V)'}
DP={'and':'&','eor':'^','sub':'-','rsb':'-','add':'+','orr':'|','bic':'&~'}      # ops de datos (rd = rn OP op2)
BASES=set()
for b in DP: BASES|={b,b+'s'}
BASES|={'mov','movs','mvn','mvns','cmp','cmn','tst','teq','lsl','lsr','asr','lsls','lsrs','asrs','mul','mla','muls',
        'ldr','ldrb','ldrh','ldrsb','ldrsh','str','strb','strh','ldm','stm','push','pop','pld','b','bx'}
def split_cond(mn):
    for base in sorted(BASES,key=len,reverse=True):
        if mn.startswith(base):
            c=mn[len(base):]
            if c in COND or c in ('','al'): return base,c
    raise ValueError('mnemonico no soportado: '+mn)

def flags_logic(r): return 'N=%s>>31; Z=(%s==0);'%(r,r)
def flags_add(): return 'N=R>>31; Z=(R==0); C=(R<A); V=((~(A^B))&(A^R))>>31;'
def flags_sub(): return 'N=R>>31; Z=(R==0); C=(A>=B); V=((A^B)&(A^R))>>31;'

def lift(binpath,start,end,name,base=0x1000,labels_extra=(),skip=()):
    """skip: lista de (lo,hi) con palabras de datos dentro de la rutina que no son instrucciones."""
    d=open(binpath,'rb').read()
    md=Cs(CS_ARCH_ARM,CS_MODE_ARM); md.detail=False
    def isskip(a): return any(lo<=a<hi for lo,hi in skip)
    cuts=sorted((max(lo,start),min(hi,end)) for lo,hi in skip if lo<end and hi>start)
    segs=[]; cur=start
    for lo,hi in cuts:
        if lo>cur: segs.append((cur,lo))
        cur=max(cur,hi)
    if cur<end: segs.append((cur,end))
    ins=[]
    for sa,sb in segs: ins+=list(md.disasm(d[sa-base:sb-base],sa))      # capstone se detiene en el primer dato: se desensambla por tramos
    got=len(ins)*4+sum(hi-lo for lo,hi in skip if start<=lo<end)
    assert got==end-start,'el desensamblado no cubre toda la rutina: faltan datos que marcar con --skip (cubre %d de %d bytes)'%(got,end-start)
    targets=set(labels_extra)
    has_bx=False
    for i in ins:
        b,c=split_cond(i.mnemonic)
        if b=='b': targets.add(int(i.op_str.lstrip('#'),0))
        if b=='bx': has_bx=True
    if has_bx: targets|={i.address for i in ins}
    out=[]
    E=out.append
    E('/* GENERADO por arm2c.py desde %s [%#x,%#x) - no editar a mano */'%(os.path.basename(binpath),start,end))
    E('#include <stdint.h>\n#include <string.h>\n#include "arm2c_rt.h"')
    E('void %s(Ctx *c, uint32_t r0, uint32_t r1, uint32_t r2, uint32_t r3, uint32_t sp, uint32_t lr) {'%name)
    E('  uint32_t r4=0,r5=0,r6=0,r7=0,r8=0,r9=0,r10=0,r11=0,r12=0, N=0,Z=0,C=0,V=0; (void)N;(void)Z;(void)C;(void)V;')
    if has_bx: E('  const uint32_t lr_in=lr;')
    for i in ins:
        a=i.address; mn=i.mnemonic; ops=i.op_str
        if a in targets: E('L_%x:;'%a)
        b,c=split_cond(mn)
        if b=='b' or b=='bx':
            if b=='bx':
                assert reg(ops)=='lr'
                cases=' '.join('case 0x%x: goto L_%x;'%(x.address,x.address) for x in ins)
                E('  %s{ if (lr==lr_in) return; switch(lr){ %s default: return; } } /* %x bx lr: retorno o salto calculado */'%(('if(%s) '%COND[c]) if c in COND else '',cases,a)); continue
            t=int(ops.lstrip('#'),0); g=COND.get(c)
            E('  %sgoto L_%x;'%(('if(%s) '%g) if g else '',t)); continue
        S=[]                                  # sentencias de esta instruccion
        if b=='pld': E('  /* pld */'); continue
        if b in DP or (b.endswith('s') and b[:-1] in DP):
            sflag=b.endswith('s'); bb=b[:-1] if sflag else b
            p=[x.strip() for x in ops.split(',',2)]; rd,rn=reg(p[0]),reg(p[1]); o=op2(p[2])
            if rn=='pc': rn='(uint32_t)0x%x'%(a+8)      # pc = direccion + 8 en modo ARM
            if bb=='rsb': A_,B_='%s'%o,rn
            else: A_,B_=rn,o
            if bb in ('sub','rsb'): expr='R=A-B;'; fl=flags_sub()
            elif bb=='add': expr='R=A+B;'; fl=flags_add()
            else: expr='R=A %s B;'%DP[bb]; fl=flags_logic('R')
            S.append('{ uint32_t A=%s,B=%s,R; %s %s%s %s=R; }'%(A_,B_,expr,fl if sflag else '',' ' if sflag else '',rd) if sflag else '%s = %s;'%(rd,{'sub':'%s - %s','add':'%s + %s','and':'%s & %s','eor':'%s ^ %s','orr':'%s | %s','bic':'%s & ~%s'}[bb]%(rn,o) if bb!='rsb' else '%s - %s'%(o,rn)))
        elif b in ('mov','movs','mvn','mvns'):
            p=[x.strip() for x in ops.split(',',1)]; rd=reg(p[0]); o=op2(p[1]); e=('~' if b.startswith('mvn') else '')+o
            S.append('{ uint32_t R=%s; %s=R; %s }'%(e,rd,flags_logic('R') if b.endswith('s') else '') if b.endswith('s') else '%s = %s;'%(rd,e))
        elif b in ('cmp','cmn','tst','teq'):
            p=[x.strip() for x in ops.split(',',1)]; A_,B_=reg(p[0]),op2(p[1])
            if b=='cmp': S.append('{ uint32_t A=%s,B=%s,R=A-B; %s }'%(A_,B_,flags_sub()))
            elif b=='cmn': S.append('{ uint32_t A=%s,B=%s,R=A+B; %s }'%(A_,B_,flags_add()))
            else: S.append('{ uint32_t R=%s %s %s; %s }'%(A_,'&' if b=='tst' else '^',B_,flags_logic('R')))
        elif b in ('lsl','lsr','asr','lsls','lsrs','asrs'):
            p=[x.strip() for x in ops.split(',')]; rd,rm,n=reg(p[0]),reg(p[1]),num(p[2])
            sf=b.endswith('s'); bb=b[:-1] if sf else b
            expr={'lsl':'A<<%d','lsr':'A>>%d','asr':'(uint32_t)((int32_t)A>>%d)'}[bb]%n
            cb={'lsl':'(A>>%d)&1'%(32-n),'lsr':'(A>>%d)&1'%(n-1),'asr':'(A>>%d)&1'%(n-1)}[bb]
            S.append('{ uint32_t A=%s,R=%s; %s=R; %s }'%(rm,expr,rd,('N=R>>31; Z=(R==0); C=%s;'%cb) if sf else ''))
        elif b in ('mul','muls','mla'):
            p=[reg(x) for x in ops.split(',')]
            S.append('%s = %s*%s%s;'%(p[0],p[1],p[2],(' + '+p[3]) if b=='mla' else ''))
            if b=='muls': S.append(flags_logic(p[0]))
        elif b in ('ldr','ldrb','ldrh','ldrsb','ldrsh','str','strb','strh'):
            sz={'ldr':32,'str':32,'ldrb':8,'strb':8,'ldrh':16,'strh':16,'ldrsb':8,'ldrsh':16}[b]
            ld=b.startswith('ld')
            m=re.match(r'(\w+), \[(.+?)\](!?)(?:, (#-?\w+|-?\w+(?:, \w+ #\w+)?))?$',ops); assert m,'ldr/str no soportado: %x %s %s'%(a,mn,ops)
            rt,inner,wb,post=reg(m.group(1)),m.group(2),m.group(3),m.group(4)
            ip=[x.strip() for x in inner.split(',',2)]; rn=reg(ip[0])
            if rn=='pc':
                assert ld and sz==32; ea=a+8+num(ip[1]); val=struct.unpack_from('<I',d,ea-base)[0]; S.append('%s = 0x%xu;'%(rt,val))
            else:
                if len(ip)==1: off='0'
                elif ip[1].startswith('#'): off='(uint32_t)%d'%num(ip[1])
                else: off=op2(', '.join(ip[1:]))
                if post: pv=num(post); addr=rn; after='%s += (uint32_t)%d;'%(rn,pv)
                else: addr='(%s+%s)'%(rn,off); after=('%s = %s;'%(rn,addr)) if wb else ''
                if ld:
                    sg={'ldrsb':'(uint32_t)(int32_t)(int8_t)','ldrsh':'(uint32_t)(int32_t)(int16_t)'}.get(b,'')
                    S.append('%s = %sLD%d(%s);'%(rt,sg,sz,addr))
                else: S.append('ST%d(%s,%s);'%(sz,addr,rt))
                if after: S.append(after)
        elif b in ('ldm','stm','push','pop'):
            if b in ('push','pop'): lst=re.match(r'\{(.*)\}$',ops).group(1); rn='sp'
            else:
                m=re.match(r'(\w+)(!?), \{(.*)\}$',ops); rn,wb,lst=reg(m.group(1)),bool(m.group(2)),m.group(3)
            regs=sorted([reg(x) for x in lst.split(',')],key=lambda r:RNUM[r]); n=len(regs)
            if b=='push':
                S.append('sp -= %d;'%(4*n)); S+=['ST32(sp+%d,%s);'%(4*k,r) for k,r in enumerate(regs)]
            elif b=='stm':
                S+=['ST32(%s+%d,%s);'%(rn,4*k,r) for k,r in enumerate(regs)]
                if wb: S.append('%s += %d;'%(rn,4*n))
            else:
                S+=['%s = LD32(%s+%d);'%(r,rn,4*k) for k,r in enumerate(regs) if r!='pc']
                if b=='pop' or wb: S.append('%s += %d;'%(rn,4*n))
                if 'pc' in regs: S.append('return; /* pop {..,pc} */')
        else: raise ValueError('no soportado: %x %s %s'%(a,mn,ops))
        g=COND.get(c)
        if g: E('  if(%s) { %s }'%(g,' '.join(S)))
        else:
            for x in S: E('  '+x)
    E('}')
    return '\n'.join(out)+'\n'

RT='''/* arm2c_rt.h - entorno de ejecucion de las rutinas generadas por arm2c.py.
   Ctx mapea las direcciones de 32 bits del binario original a memoria nativa. En un port, P() puede ser la identidad
   (restando una base) o apuntar directamente a los buffers reales. */
#ifndef ARM2C_RT_H
#define ARM2C_RT_H
#include <stdint.h>
#include <string.h>
typedef struct { uint8_t *mem; uint8_t *stk; uint32_t stk_lo, stk_sz; } Ctx;
static inline uint8_t *P_(Ctx *c, uint32_t a){ uint32_t o=a-c->stk_lo; return o<c->stk_sz ? c->stk+o : c->mem+a; }
#define LD32(a) ({uint32_t v_; memcpy(&v_,P_(c,(a)),4); v_;})
#define LD16(a) ({uint16_t v_; memcpy(&v_,P_(c,(a)),2); (uint32_t)v_;})
#define LD8(a)  ((uint32_t)*P_(c,(a)))
#define ST32(a,v) do{uint32_t v_=(v); memcpy(P_(c,(a)),&v_,4);}while(0)
#define ST16(a,v) do{uint16_t v_=(uint16_t)(v); memcpy(P_(c,(a)),&v_,2);}while(0)
#define ST8(a,v)  do{*P_(c,(a))=(uint8_t)(v);}while(0)
#endif
'''
if __name__=='__main__':
    binp=os.environ.get('PAYBACK_ROOT','/tmp/ipa/Payload/Payback.app')+'/Payback'
    start,end,name=int(sys.argv[1],16),int(sys.argv[2],16),sys.argv[3]
    outdir=sys.argv[4] if len(sys.argv)>4 else '.'
    skip=[tuple(int(x,16) for x in r.split('-')) for r in sys.argv[5].split(',')] if len(sys.argv)>5 else []
    open(os.path.join(outdir,'arm2c_rt.h'),'w').write(RT)
    open(os.path.join(outdir,name+'.c'),'w').write(lift(binp,start,end,name,skip=skip))
    print('generado',os.path.join(outdir,name+'.c'))
