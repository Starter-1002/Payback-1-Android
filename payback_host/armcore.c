/* armcore.c - interprete de ARMv6 (modo ARM) + VFP de simple precision.
   Solo implementa lo que usa Payback; cualquier otra instruccion detiene la ejecucion con un mensaje. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "armcore.h"

#define UNLIKELY(x) __builtin_expect(!!(x),0)

static void fault(CPU *c, const char *why, uint32_t insn){
  fprintf(stderr,"[armcore] %s: insn=%08x pc=%08x lr=%08x sp=%08x (icount=%llu)\n",why,insn,c->r[15],c->r[14],c->r[13],(unsigned long long)c->icount);
  c->halt=2;
}
static inline uint32_t rd32(CPU *c, uint32_t a){ if(UNLIKELY(a>c->memsz-4)){ fault(c,"lectura fuera de rango",a); return 0;} uint32_t v; memcpy(&v,c->mem+a,4); return v; }
static inline uint32_t rd16(CPU *c, uint32_t a){ if(UNLIKELY(a>c->memsz-2)){ fault(c,"lectura fuera de rango",a); return 0;} uint16_t v; memcpy(&v,c->mem+a,2); return v; }
static inline uint32_t rd8 (CPU *c, uint32_t a){ if(UNLIKELY(a>=c->memsz)){ fault(c,"lectura fuera de rango",a); return 0;} return c->mem[a]; }
static inline void wr32(CPU *c, uint32_t a, uint32_t v){ if(UNLIKELY(a>c->memsz-4)){ fault(c,"escritura fuera de rango",a); return;} memcpy(c->mem+a,&v,4); }
static inline void wr16(CPU *c, uint32_t a, uint32_t v){ if(UNLIKELY(a>c->memsz-2)){ fault(c,"escritura fuera de rango",a); return;} uint16_t h=(uint16_t)v; memcpy(c->mem+a,&h,2); }
static inline void wr8 (CPU *c, uint32_t a, uint32_t v){ if(UNLIKELY(a>=c->memsz)){ fault(c,"escritura fuera de rango",a); return;} c->mem[a]=(uint8_t)v; }

void cpu_set_hook(CPU *c, uint32_t addr, HookFn fn){
  if(!c->hooks){ c->hook_lo=0x1000; c->hook_span=0x160000; c->hooks=calloc(c->hook_span/4,sizeof(HookFn)); }
  c->hooks[(addr-c->hook_lo)>>2]=fn;
}

#define LIKELY(x) __builtin_expect(!!(x),1)

static inline int condpass(CPU *c, uint32_t cond){
  if(LIKELY(cond==14)) return 1;
  switch(cond){
    case 0: return c->Z;  case 1: return !c->Z; case 2: return c->C;  case 3: return !c->C;
    case 4: return c->N;  case 5: return !c->N; case 6: return c->V;  case 7: return !c->V;
    case 8: return c->C && !c->Z; case 9: return !c->C || c->Z;
    case 10: return c->N==c->V;  case 11: return c->N!=c->V;
    case 12: return !c->Z && c->N==c->V; case 13: return c->Z || c->N!=c->V;
    default: return 1;
  }
}
/* desplazador con cantidad inmediata (type: 0 LSL,1 LSR,2 ASR,3 ROR/RRX); el carry entra/sale por *cy */
static inline uint32_t shift_imm(CPU *c, uint32_t v, uint32_t type, uint32_t amt, uint32_t *cy){
  if(LIKELY(type==0 && amt==0)) return v;
  switch(type){
    case 0: *cy=(v>>(32-amt))&1; return v<<amt;
    case 1: if(amt==0){ *cy=v>>31; return 0; } *cy=(v>>(amt-1))&1; return v>>amt;
    case 2: if(amt==0){ *cy=v>>31; return (uint32_t)((int32_t)v>>31); } *cy=(v>>(amt-1))&1; return (uint32_t)((int32_t)v>>amt);
    default:if(amt==0){ uint32_t r=(c->C<<31)|(v>>1); *cy=v&1; return r; } *cy=(v>>(amt-1))&1; return (v>>amt)|(v<<(32-amt));
  }
}
static inline uint32_t shift_reg(uint32_t v, uint32_t type, uint32_t amt, uint32_t *cy){
  amt&=255; if(amt==0) return v;
  switch(type){
    case 0: if(amt<32){ *cy=(v>>(32-amt))&1; return v<<amt; } if(amt==32){ *cy=v&1; return 0; } *cy=0; return 0;
    case 1: if(amt<32){ *cy=(v>>(amt-1))&1; return v>>amt; } if(amt==32){ *cy=v>>31; return 0; } *cy=0; return 0;
    case 2: if(amt<32){ *cy=(v>>(amt-1))&1; return (uint32_t)((int32_t)v>>amt); } *cy=v>>31; return (uint32_t)((int32_t)v>>31);
    default:{ uint32_t a=amt&31; if(a==0){ *cy=v>>31; return v; } *cy=(v>>(a-1))&1; return (v>>a)|(v<<(32-a)); }
  }
}
static inline void setNZ(CPU *c, uint32_t r){ c->N=r>>31; c->Z=(r==0); }
static inline float getF(CPU *c,int i){ float f; memcpy(&f,&c->s[i],4); return f; }
static inline void  setF(CPU *c,int i,float f){ memcpy(&c->s[i],&f,4); }

/* ---------------- VFP (simple y doble precision) ---------------- */
static inline double getD(CPU *c,int i){ uint64_t u=((uint64_t)c->s[2*i+1]<<32)|c->s[2*i]; double d; memcpy(&d,&u,8); return d; }
static inline void  setD(CPU *c,int i,double d){ uint64_t u; memcpy(&u,&d,8); c->s[2*i]=(uint32_t)u; c->s[2*i+1]=(uint32_t)(u>>32); }
static inline uint32_t cmpflags(double a,double b){ if(isnan(a)||isnan(b)) return 0x3; if(a==b) return 0x6; if(a<b) return 0x8; return 0x2; }
static inline uint32_t f2i(double f,int is_signed){
  if(isnan(f)) return 0;
  if(is_signed){ if(f>=2147483648.0) return 0x7FFFFFFFu; if(f<=-2147483648.0) return 0x80000000u; return (uint32_t)(int32_t)f; }
  if(f<=0) return 0;
  if(f>=4294967296.0) return 0xFFFFFFFFu;
  return (uint32_t)f;
}
/* datos: cond 1110 pDqr Vn Vd 101 sz N op M 0 Vm */
static int exec_vfp_dp(CPU *c, uint32_t insn){
  int dbl=((insn>>8)&15)==11;
  uint32_t Vd=(insn>>12)&15,Vn=(insn>>16)&15,Vm=insn&15,D=(insn>>22)&1,N=(insn>>7)&1,M=(insn>>5)&1;
  uint32_t sd=(Vd<<1)|D, sn=(Vn<<1)|N, sm=(Vm<<1)|M, dd=(D<<4)|Vd, dn=(N<<4)|Vn, dm=(M<<4)|Vm;
  uint32_t p=(insn>>23)&1,q=(insn>>21)&1,r=(insn>>20)&1,op=(insn>>6)&1, opc=(p<<3)|(q<<1)|r;
  if(!dbl){
    switch(opc){
      case 0: { float t=getF(c,sn)*getF(c,sm); setF(c,sd, op? getF(c,sd)-t : getF(c,sd)+t); return 1; }          /* VMLA / VMLS */
      case 1: { float t=getF(c,sn)*getF(c,sm); setF(c,sd, op? t-getF(c,sd) : -t-getF(c,sd)); return 1; }        /* VNMLS / VNMLA */
      case 2: { float t=getF(c,sn)*getF(c,sm); setF(c,sd, op? -t : t); return 1; }                              /* VMUL / VNMUL */
      case 3: setF(c,sd, op? getF(c,sn)-getF(c,sm) : getF(c,sn)+getF(c,sm)); return 1;                          /* VADD / VSUB */
      case 8: setF(c,sd, getF(c,sn)/getF(c,sm)); return 1;                                                       /* VDIV */
      case 11: {
        if(!op){ uint32_t imm=((insn>>12)&0xF0)|(insn&15), b=(imm>>6)&1;                                        /* VMOV Sd,#imm */
          c->s[sd]=((imm>>7)<<31)|((b?0u:1u)<<30)|((b?0x1Fu:0u)<<25)|((imm&0x3F)<<19); return 1; }
        uint32_t opc2=(insn>>16)&15;
        switch(opc2){
          case 0: if(N) setF(c,sd,fabsf(getF(c,sm))); else c->s[sd]=c->s[sm]; return 1;                          /* VABS / VMOV */
          case 1: if(N) setF(c,sd,sqrtf(getF(c,sm))); else c->s[sd]=c->s[sm]^0x80000000u; return 1;               /* VSQRT / VNEG */
          case 4: case 5: c->fp_nzcv=cmpflags(getF(c,sd), opc2==5? 0.0 : getF(c,sm)); return 1;                  /* VCMP / VCMPE */
          case 7: setD(c,dd,(double)getF(c,sm)); return 1;                                                        /* VCVT.F64.F32 */
          case 8: setF(c,sd, N? (float)(int32_t)c->s[sm] : (float)c->s[sm]); return 1;                           /* VCVT int -> f32 */
          case 12: case 13: c->s[sd]=f2i(getF(c,sm),opc2==13); return 1;                                          /* VCVT f32 -> int */
          default: break;
        }
        break; }
    }
  } else {
    switch(opc){
      case 0: { double t=getD(c,dn)*getD(c,dm); setD(c,dd, op? getD(c,dd)-t : getD(c,dd)+t); return 1; }
      case 1: { double t=getD(c,dn)*getD(c,dm); setD(c,dd, op? t-getD(c,dd) : -t-getD(c,dd)); return 1; }
      case 2: { double t=getD(c,dn)*getD(c,dm); setD(c,dd, op? -t : t); return 1; }
      case 3: setD(c,dd, op? getD(c,dn)-getD(c,dm) : getD(c,dn)+getD(c,dm)); return 1;
      case 8: setD(c,dd, getD(c,dn)/getD(c,dm)); return 1;
      case 11: {
        if(!op){ uint32_t imm=((insn>>12)&0xF0)|(insn&15), b=(imm>>6)&1;                                        /* VMOV Dd,#imm */
          uint64_t bits=((uint64_t)(imm>>7)<<63)|((uint64_t)(b?0:1)<<62)|((uint64_t)(b?0xFF:0)<<54)|((uint64_t)(imm&0x3F)<<48);
          c->s[2*dd]=(uint32_t)bits; c->s[2*dd+1]=(uint32_t)(bits>>32); return 1; }
        uint32_t opc2=(insn>>16)&15;
        switch(opc2){
          case 0: if(N) setD(c,dd,fabs(getD(c,dm))); else { c->s[2*dd]=c->s[2*dm]; c->s[2*dd+1]=c->s[2*dm+1]; } return 1;
          case 1: if(N) setD(c,dd,sqrt(getD(c,dm))); else { c->s[2*dd]=c->s[2*dm]; c->s[2*dd+1]=c->s[2*dm+1]^0x80000000u; } return 1;
          case 4: case 5: c->fp_nzcv=cmpflags(getD(c,dd), opc2==5? 0.0 : getD(c,dm)); return 1;
          case 7: setF(c,sd,(float)getD(c,dm)); return 1;                                                          /* VCVT.F32.F64 */
          case 8: setD(c,dd, N? (double)(int32_t)c->s[sm] : (double)c->s[sm]); return 1;                           /* VCVT int -> f64 */
          case 12: case 13: c->s[sd]=f2i(getD(c,dm),opc2==13); return 1;                                           /* VCVT f64 -> int */
          default: break;
        }
        break; }
    }
  }
  fault(c,"instruccion VFP no implementada",insn); return 0;
}

static int exec_cp(CPU *c, uint32_t insn, uint32_t pc){
  uint32_t cls=(insn>>24)&15, cp=(insn>>8)&15;
  if(cp!=10 && cp!=11){ fault(c,"coprocesador no VFP",insn); return 0; }
  int dbl=(cp==11);
  if(cls==0xE){
    if(!(insn&0x10)) return exec_vfp_dp(c,insn);
    uint32_t rt=(insn>>12)&15;
    if(!dbl && ((insn>>21)&7)==0){                            /* VMOV Sn <-> Rt */
      uint32_t sn=(((insn>>16)&15)<<1)|((insn>>7)&1);
      if(insn&0x100000) c->r[rt]=c->s[sn]; else c->s[sn]=c->r[rt];
      return 1;
    }
    if(!dbl && ((insn>>21)&7)==7 && ((insn>>16)&15)==1){      /* VMRS / VMSR FPSCR */
      if(insn&0x100000){
        if(rt==15){ c->N=(c->fp_nzcv>>3)&1; c->Z=(c->fp_nzcv>>2)&1; c->C=(c->fp_nzcv>>1)&1; c->V=c->fp_nzcv&1; }
        else c->r[rt]=c->fp_nzcv<<28;
      } else c->fp_nzcv=c->r[rt]>>28;
      return 1;
    }
    fault(c,"transferencia VFP no implementada",insn); return 0;
  }
  if(cls==0xC && ((insn>>21)&7)==2){                           /* VMOV Dm <-> Rt,Rt2  /  Sm,Sm+1 <-> Rt,Rt2 */
    uint32_t rt=(insn>>12)&15, rt2=(insn>>16)&15, L=(insn>>20)&1;
    uint32_t idx= dbl ? 2*(((insn>>5)&1)<<4|(insn&15)) : (((insn&15)<<1)|((insn>>5)&1));
    if(L){ c->r[rt]=c->s[idx]; c->r[rt2]=c->s[idx+1]; } else { c->s[idx]=c->r[rt]; c->s[idx+1]=c->r[rt2]; }
    return 1;
  }
  if(cls==0xD || cls==0xC){                                    /* VLDR/VSTR/VLDM/VSTM/VPUSH/VPOP */
    uint32_t P=(insn>>24)&1,U=(insn>>23)&1,W=(insn>>21)&1,L=(insn>>20)&1,rn=(insn>>16)&15,imm=insn&0xFF;
    uint32_t vd= dbl ? 2*((((insn>>22)&1)<<4)|((insn>>12)&15)) : ((((insn>>12)&15)<<1)|((insn>>22)&1));
    uint32_t base= rn==15 ? ((pc+8)&~3u) : c->r[rn];
    if(P && !W){                                               /* VLDR / VSTR */
      uint32_t a= U? base+imm*4 : base-imm*4, words= dbl? 2 : 1;
      for(uint32_t i=0;i<words;i++){ if(L) c->s[vd+i]=rd32(c,a+4*i); else wr32(c,a+4*i,c->s[vd+i]); }
      return 1;
    }
    uint32_t n=imm, a= U? base : base-n*4;                     /* imm8 = numero de palabras (2 por doble) */
    for(uint32_t i=0;i<n;i++){ if(L) c->s[vd+i]=rd32(c,a+4*i); else wr32(c,a+4*i,c->s[vd+i]); }
    if(W) c->r[rn]= U? base+n*4 : base-n*4;
    return 1;
  }
  fault(c,"instruccion de coprocesador no implementada",insn); return 0;
}

/* ---------------- ejecucion ---------------- */
static inline uint32_t reg_pc(CPU *c, uint32_t n, uint32_t pc, uint32_t extra){ return n==15 ? pc+8+extra : c->r[n]; }

/* devuelve 1 si ha escrito el pc */
static int exec_dp(CPU *c, uint32_t insn, uint32_t pc, uint32_t op2, uint32_t shc, uint32_t rnval){
  uint32_t opc=(insn>>21)&15, S=(insn>>20)&1, rd=(insn>>12)&15, res=0, a=rnval, b=op2;
  int wr=1, arith=0, sub=0; uint64_t t;
  switch(opc){
    case 0: res=a&b; break;            case 1: res=a^b; break;
    case 2: res=a-b; arith=1; sub=1; break;   case 3: res=b-a; arith=1; sub=2; break;
    case 4: res=a+b; arith=1; break;   case 5: res=a+b+c->C; arith=3; break;
    case 6: res=a-b-(1-c->C); arith=4; break; case 7: res=b-a-(1-c->C); arith=5; break;
    case 8: res=a&b; wr=0; break;      case 9: res=a^b; wr=0; break;
    case 10: res=a-b; wr=0; arith=1; sub=1; break; case 11: res=a+b; wr=0; arith=1; break;
    case 12: res=a|b; break;           case 13: res=b; break;
    case 14: res=a&~b; break;          default: res=~b; break;
  }
  if(S){
    if(rd==15 && wr){ fault(c,"S con Rd=pc (retorno de excepcion) no soportado",insn); return 1; }
    if(!arith){ setNZ(c,res); c->C=shc; }
    else {
      uint32_t x,y,cin;
      switch(arith){
        case 1: if(sub==1){ x=a; y=~b; cin=1; } else if(sub==2){ x=b; y=~a; cin=1; } else { x=a; y=b; cin=0; } break;
        case 3: x=a; y=b; cin=c->C; break;
        case 4: x=a; y=~b; cin=c->C; break;
        default:x=b; y=~a; cin=c->C; break;
      }
      t=(uint64_t)x+y+cin; res=(uint32_t)t; c->C=(uint32_t)(t>>32); c->V=((~(x^y))&(x^res))>>31; setNZ(c,res);
    }
  }
  if(wr){ if(rd==15){ c->r[15]=res&~3u; return 1; } c->r[rd]=res; }
  return 0;
}

static void do_ldm_stm(CPU *c, uint32_t insn, uint32_t pc){
  uint32_t P=(insn>>24)&1,U=(insn>>23)&1,S=(insn>>22)&1,W=(insn>>21)&1,L=(insn>>20)&1,rn=(insn>>16)&15,list=insn&0xFFFF;
  if(S){ fault(c,"LDM/STM con S no soportado",insn); return; }
  uint32_t n=__builtin_popcount(list), base=c->r[rn], start, wb;
  if(U){ start= P? base+4 : base; wb=base+4*n; } else { start= P? base-4*n : base-4*n+4; wb=base-4*n; }
  uint32_t a=start;
  int pcw=0;
  for(int i=0;i<16;i++) if(list&(1u<<i)){
    if(L){ uint32_t v=rd32(c,a); if(i==15){ c->r[15]=v&~3u; pcw=1; } else c->r[i]=v; }
    else wr32(c,a, i==15? pc+8 : c->r[i]);
    a+=4;
  }
  if(W && !(L && (list&(1u<<rn)))) c->r[rn]=wb;
  if(!pcw) c->r[15]=pc+4;
}

static void step(CPU *c){
  uint32_t pc=c->r[15], insn=rd32(c,pc), cond=insn>>28;
  c->icount++;
  if(cond==0xF){
    if((insn&0xFD70F000u)==0xF550F000u || (insn&0xFD70F000u)==0xF450F000u){ c->r[15]=pc+4; return; }   /* PLD */
    fault(c,"instruccion incondicional no implementada",insn); return;
  }
  if(!condpass(c,cond)){ c->r[15]=pc+4; return; }
  switch((insn>>25)&7){
  case 0: {
    if((insn&0x0FC000F0u)==0x00000090u){                       /* MUL / MLA */
      uint32_t rd=(insn>>16)&15,rn=(insn>>12)&15,rs=(insn>>8)&15,rm=insn&15,res=c->r[rm]*c->r[rs];
      if(insn&0x200000) res+=c->r[rn];
      c->r[rd]=res; if(insn&0x100000) setNZ(c,res);
      c->r[15]=pc+4; return;
    }
    if((insn&0x0F8000F0u)==0x00800090u){                       /* UMULL/UMLAL/SMULL/SMLAL */
      uint32_t rdhi=(insn>>16)&15,rdlo=(insn>>12)&15,rs=(insn>>8)&15,rm=insn&15; uint64_t r;
      if(insn&0x400000) r=(uint64_t)((int64_t)(int32_t)c->r[rm]*(int64_t)(int32_t)c->r[rs]); else r=(uint64_t)c->r[rm]*c->r[rs];
      if(insn&0x200000) r+=((uint64_t)c->r[rdhi]<<32)|c->r[rdlo];
      c->r[rdlo]=(uint32_t)r; c->r[rdhi]=(uint32_t)(r>>32);
      if(insn&0x100000){ c->N=(uint32_t)(r>>63); c->Z=(r==0); }
      c->r[15]=pc+4; return;
    }
    if((insn&0x0E000090u)==0x00000090u && (insn&0x60)!=0){      /* LDRH/STRH/LDRSB/LDRSH/LDRD/STRD */
      uint32_t P=(insn>>24)&1,U=(insn>>23)&1,I=(insn>>22)&1,W=(insn>>21)&1,L=(insn>>20)&1,rn=(insn>>16)&15,rd=(insn>>12)&15,sh=(insn>>5)&3;
      uint32_t off= I? (((insn>>4)&0xF0)|(insn&15)) : c->r[insn&15];
      uint32_t base=reg_pc(c,rn,pc,0), oa= U? base+off : base-off, addr= P? oa : base;
      if(L){
        uint32_t v;
        if(sh==1) v=rd16(c,addr); else if(sh==2) v=(uint32_t)(int32_t)(int8_t)rd8(c,addr); else v=(uint32_t)(int32_t)(int16_t)rd16(c,addr);
        if(rd==15){ fault(c,"LDRH a pc",insn); return; }
        c->r[rd]=v;
      } else if(sh==1) wr16(c,addr,c->r[rd]);
      else if(sh==2){ c->r[rd]=rd32(c,addr); c->r[rd+1]=rd32(c,addr+4); }                       /* LDRD */
      else { wr32(c,addr,c->r[rd]); wr32(c,addr+4,c->r[rd+1]); }                                /* STRD */
      if(!P || W) c->r[rn]=oa;
      c->r[15]=pc+4; return;
    }
    if((insn&0x0FFFFFD0u)==0x012FFF10u){                       /* BX / BLX reg */
      uint32_t t=c->r[insn&15];
      if(t&1){ fault(c,"salto a Thumb no soportado",insn); return; }
      if(insn&0x20) c->r[14]=pc+4;
      c->r[15]=t&~3u; return;
    }
    if((insn&0x0FFF0FF0u)==0x016F0F10u){ uint32_t v=c->r[insn&15]; c->r[(insn>>12)&15]= v? (uint32_t)__builtin_clz(v):32; c->r[15]=pc+4; return; }   /* CLZ */
    if((insn&0x0FF000F0u)==0x01600080u){                       /* SMULxy */
      uint32_t rd=(insn>>16)&15,rs=(insn>>8)&15,rm=insn&15,x=(insn>>5)&1,y=(insn>>6)&1;
      int32_t a=(int16_t)(x? c->r[rm]>>16 : c->r[rm]), b=(int16_t)(y? c->r[rs]>>16 : c->r[rs]);
      c->r[rd]=(uint32_t)(a*b); c->r[15]=pc+4; return;
    }
    if((insn&0x0FF000F0u)==0x01000080u){                       /* SMLAxy */
      uint32_t rd=(insn>>16)&15,rn=(insn>>12)&15,rs=(insn>>8)&15,rm=insn&15,x=(insn>>5)&1,y=(insn>>6)&1;
      int32_t a=(int16_t)(x? c->r[rm]>>16 : c->r[rm]), b=(int16_t)(y? c->r[rs]>>16 : c->r[rs]);
      int64_t r=(int64_t)a*b+(int32_t)c->r[rn]; c->r[rd]=(uint32_t)r;
      if(r!=(int32_t)r) c->Z=c->Z; /* Q (saturacion) no se modela */
      c->r[15]=pc+4; return;
    }
    if((insn&0x90)==0x90){ fault(c,"instruccion 000 no implementada",insn); return; }
    /* proceso de datos, operando registro (con desplazamiento inmediato o por registro) */
    uint32_t rm=insn&15, type=(insn>>5)&3, shc=c->C, op2, rn=(insn>>16)&15, rnv;
    if(insn&0x10){ uint32_t rs=(insn>>8)&15; op2=shift_reg(reg_pc(c,rm,pc,4),type,reg_pc(c,rs,pc,4),&shc); rnv=reg_pc(c,rn,pc,4); }
    else { op2=shift_imm(c,reg_pc(c,rm,pc,0),type,(insn>>7)&31,&shc); rnv=reg_pc(c,rn,pc,0); }
    if((insn&0x01900000u)==0x01000000u && !(insn&0x100000)){ fault(c,"MRS/MSR no soportado",insn); return; }
    if(!exec_dp(c,insn,pc,op2,shc,rnv)) c->r[15]=pc+4;
    return;
  }
  case 1: {                                                    /* proceso de datos con inmediato */
    uint32_t rot=((insn>>8)&15)*2, imm=insn&0xFF, op2= rot? (imm>>rot)|(imm<<(32-rot)) : imm, shc=c->C;
    if(rot) shc=op2>>31;
    uint32_t rn=(insn>>16)&15, rnv=reg_pc(c,rn,pc,0);
    if(!exec_dp(c,insn,pc,op2,shc,rnv)) c->r[15]=pc+4;
    return;
  }
  case 2: case 3: {
    if(((insn>>25)&7)==3 && (insn&0x10)){                       /* instrucciones de medios (ARMv6) */
      uint32_t rd=(insn>>12)&15,rm=insn&15,rn=(insn>>16)&15,rot=((insn>>10)&3)*8, v=c->r[rm]; v= rot? (v>>rot)|(v<<(32-rot)) : v;
      uint32_t hi=insn&0x0FF003F0u;
      if(hi==0x06A00070u){ c->r[rd]=(uint32_t)(int32_t)(int8_t)v  + (rn==15?0:c->r[rn]); c->r[15]=pc+4; return; }   /* SXTB / SXTAB */
      if(hi==0x06B00070u){ c->r[rd]=(uint32_t)(int32_t)(int16_t)v + (rn==15?0:c->r[rn]); c->r[15]=pc+4; return; }   /* SXTH / SXTAH */
      if(hi==0x06E00070u){ c->r[rd]=(v&0xFF)   + (rn==15?0:c->r[rn]); c->r[15]=pc+4; return; }                      /* UXTB / UXTAB */
      if(hi==0x06F00070u){ c->r[rd]=(v&0xFFFF) + (rn==15?0:c->r[rn]); c->r[15]=pc+4; return; }                      /* UXTH / UXTAH */
      if((insn&0x0FFF0FF0u)==0x06BF0F30u){ uint32_t x=c->r[rm]; c->r[rd]=__builtin_bswap32(x); c->r[15]=pc+4; return; }                 /* REV */
      if((insn&0x0FFF0FF0u)==0x06BF0FB0u){ uint32_t x=c->r[rm]; c->r[rd]=((x&0x00FF00FFu)<<8)|((x>>8)&0x00FF00FFu); c->r[15]=pc+4; return; } /* REV16 */
      fault(c,"instruccion de medios no implementada",insn); return;
    }
    uint32_t I=(insn>>25)&1,P=(insn>>24)&1,U=(insn>>23)&1,B=(insn>>22)&1,W=(insn>>21)&1,L=(insn>>20)&1,rn=(insn>>16)&15,rd=(insn>>12)&15;
    uint32_t off;
    if(!I) off=insn&0xFFF;
    else { uint32_t cy=c->C; off=shift_imm(c,reg_pc(c,insn&15,pc,0),(insn>>5)&3,(insn>>7)&31,&cy); }
    uint32_t base=reg_pc(c,rn,pc,0), oa= U? base+off : base-off, addr= P? oa : base;
    if(L){
      uint32_t v= B? rd8(c,addr) : rd32(c,addr);
      if(!P || W) c->r[rn]=oa;
      if(rd==15){ if(v&1){ fault(c,"LDR a pc con bit0 (Thumb)",insn); return; } c->r[15]=v&~3u; return; }
      c->r[rd]=v;
    } else {
      uint32_t v= rd==15? pc+8 : c->r[rd];
      if(B) wr8(c,addr,v); else wr32(c,addr,v);
      if(!P || W) c->r[rn]=oa;
    }
    c->r[15]=pc+4; return;
  }
  case 4: do_ldm_stm(c,insn,pc); return;
  case 5: {                                                    /* B / BL */
    int32_t off=(int32_t)(insn<<8)>>6;
    if(insn&0x01000000) c->r[14]=pc+4;
    c->r[15]=pc+8+off; return;
  }
  case 6: case 7: {
    if(((insn>>24)&15)==0xF){ fault(c,"SVC no soportado",insn); return; }
    if(exec_cp(c,insn,pc) && !c->halt) c->r[15]=pc+4;
    return;
  }
  }
}

void cpu_run(CPU *c, uint64_t max_ins){
  uint64_t end = max_ins ? c->icount+max_ins : ~0ull;
  while(!c->halt && c->icount<end){
    uint32_t pc=c->r[15];
    if(UNLIKELY(pc==c->stop_pc)){ c->halt=5; break; }
    if(UNLIKELY(c->hooks!=NULL)){ uint32_t o=pc-c->hook_lo; if(UNLIKELY(o<c->hook_span)){ HookFn h=c->hooks[o>>2]; if(UNLIKELY(h!=NULL && h(c))) continue; } }
    step(c);
  }
}
