/* hle.c - simulacion de alto nivel de las ~69 importaciones del sistema que usa Payback (libc, UIKit, AudioUnit...).
   Misma semantica que el arnes de Python (emu.py) para poder comparar ejecuciones. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <sys/stat.h>
#include "hle.h"

typedef void (*ShimFn)(CPU*, HLE*);
static const struct { uint32_t addr; const char *name; } STUBS[] = {
#include "imports.inc"
};
#define NSTUBS (sizeof(STUBS)/sizeof(STUBS[0]))
#define STUB_LO 0x158ac4u
static ShimFn stubfn[NSTUBS];
static const char *stubname[NSTUBS];
#define MAXFILES 65536
static FILE *files[MAXFILES]; static int next_fid=100;   /* los identificadores no se reutilizan (como en el arnes de Python) */

static inline uint32_t A(CPU *c,int i){ return i<4 ? c->r[i] : cpu_rd32(c,c->r[13]+4*(i-4)); }
static const char *cstr(CPU *c,uint32_t a){ return a==0 ? "(null)" : (const char*)(c->mem+a); }
static void ret(CPU *c,uint32_t v){ c->r[0]=v; }

/* ---- formato tipo printf (misma semantica que cfmt() de Python: se ignora la precision) ---- */
static int format(CPU *c, char *out, size_t cap, const char *fmt, int ai){
  size_t n=0; const char *p=fmt;
  #define PUT(ch) do{ if(n+1<cap) out[n]=(ch); n++; }while(0)
  while(*p){
    if(*p!='%'){ PUT(*p); p++; continue; }
    const char *q=p+1; int left=0,zero=0; 
    while(*q=='-'||*q=='0'||*q==' '){ if(*q=='-') left=1; if(*q=='0') zero=1; q++; }
    int width=0; while(*q>='0'&&*q<='9'){ width=width*10+(*q-'0'); q++; }
    if(*q=='.'){ q++; while(*q>='0'&&*q<='9') q++; }
    while(*q=='l'||*q=='h') q++;
    char cv=*q;
    if(!strchr("sdiuxXcf%",cv) || cv==0){ PUT(*p); p++; continue; }
    p=q+1;
    if(cv=='%'){ PUT('%'); continue; }
    uint32_t v=A(c,ai++); char tmp[64]; const char *t=tmp;
    if(cv=='s') t=cstr(c,v);
    else if(cv=='d'||cv=='i') snprintf(tmp,sizeof tmp,"%d",(int32_t)v);
    else if(cv=='u') snprintf(tmp,sizeof tmp,"%u",v);
    else if(cv=='x') snprintf(tmp,sizeof tmp,"%x",v);
    else if(cv=='X') snprintf(tmp,sizeof tmp,"%X",v);
    else if(cv=='c') snprintf(tmp,sizeof tmp,"%c",(int)(v&255));
    else snprintf(tmp,sizeof tmp,"?");
    int len=(int)strlen(t), pad=width>len? width-len : 0;
    if(!left){ for(int i=0;i<pad;i++) PUT(zero?'0':' '); }
    for(int i=0;i<len;i++) PUT(t[i]);
    if(left){ for(int i=0;i<pad;i++) PUT(' '); }
  }
  if(cap) out[n<cap? n : cap-1]=0;
  return (int)n;
}

/* ---- shims ---- */
static void sh_sprintf(CPU *c,HLE *h){ (void)h; char buf[8192]; int n=format(c,buf,sizeof buf,cstr(c,A(c,1)),2); memcpy(c->mem+A(c,0),buf,(size_t)n<sizeof buf? (size_t)n+1 : sizeof buf); ret(c,(uint32_t)n); }
static void sh_snprintf(CPU *c,HLE *h){ (void)h; char buf[8192]; int n=format(c,buf,sizeof buf,cstr(c,A(c,2)),3); uint32_t cap=A(c,1); if(cap){ size_t m=(size_t)n<cap-1? (size_t)n : cap-1; memcpy(c->mem+A(c,0),buf,m); c->mem[A(c,0)+m]=0; } ret(c,(uint32_t)n); }
static void sh_printf(CPU *c,HLE *h){ (void)h; ret(c,0); }
static void sh_fopen(CPU *c,HLE *h){
  const char *p=cstr(c,A(c,0)), *m=cstr(c,A(c,1)); FILE *f=NULL; size_t dl=strlen(h->docs);
  if(m[0]=='w'||m[0]=='a'||strchr(m,'+')){
    if(strncmp(p,h->docs,dl)==0 && p[dl]=='/') f=fopen(p,m);
  } else if(access(p,F_OK)==0) f=fopen(p,"rb");
  if(!f){ ret(c,0); return; }
  if(next_fid>=MAXFILES){ fclose(f); ret(c,0); return; }
  files[next_fid]=f; ret(c,(uint32_t)next_fid++);
}
static FILE *F(uint32_t id){ return id<MAXFILES? files[id] : NULL; }
static void sh_fread(CPU *c,HLE *h){ (void)h; FILE *f=F(A(c,3)); uint32_t sz=A(c,1),n=A(c,2); size_t got=0;
  if(f && (uint64_t)A(c,0)+(uint64_t)sz*n<=c->memsz) got=fread(c->mem+A(c,0),1,(size_t)sz*n,f);
  ret(c,sz? (uint32_t)(got/sz) : 0); }
static void sh_fwrite(CPU *c,HLE *h){ (void)h; FILE *f=F(A(c,3)); if(f){ fwrite(c->mem+A(c,0),1,(size_t)A(c,1)*A(c,2),f); ret(c,A(c,2)); } else ret(c,0); }
static void sh_fclose(CPU *c,HLE *h){ (void)h; uint32_t id=A(c,0); if(F(id)){ fclose(files[id]); files[id]=NULL; } ret(c,0); }
static void sh_fgets(CPU *c,HLE *h){ (void)h; FILE *f=F(A(c,2)); uint32_t cap=A(c,1); if(f && cap>1 && fgets((char*)c->mem+A(c,0),(int)cap,f)) ret(c,A(c,0)); else ret(c,0); }
static void sh_fgetc(CPU *c,HLE *h){ (void)h; FILE *f=F(A(c,0)); ret(c,f? (uint32_t)fgetc(f) : 0xFFFFFFFFu); }
static void sh_feof(CPU *c,HLE *h){ (void)h; FILE *f=F(A(c,0)); ret(c,f? (uint32_t)(feof(f)!=0) : 1); }
static void sh_stat(CPU *c,HLE *h){ (void)h; const char *p=cstr(c,A(c,0)); struct stat st;
  if(stat(p,&st)==0){ uint64_t sz=(uint64_t)st.st_size; memcpy(c->mem+A(c,1)+60,&sz,8); ret(c,0); } else ret(c,0xFFFFFFFFu); }
static void sh_statvfs(CPU *c,HLE *h){ (void)h; uint32_t v[7]={4096,4096,1000000,1000000,1000000,0,0}; memcpy(c->mem+A(c,1),v,sizeof v); ret(c,0); }
static void sh_malloc(CPU *c,HLE *h){ uint32_t n=(A(c,0)+15)&~15u; ret(c,h->heap); h->heap+=n; }
static void sh_realloc(CPU *c,HLE *h){ uint32_t n=(A(c,1)+15)&~15u, old=A(c,0), sz=A(c,1); uint32_t p=h->heap; h->heap+=n; if(old){ uint32_t m= sz<n? sz : n; memmove(c->mem+p,c->mem+old,m); } ret(c,p); }
static void sh_free(CPU *c,HLE *h){ (void)h; ret(c,0); }
static void sh_memcpy(CPU *c,HLE *h){ (void)h; uint32_t d=A(c,0); memmove(c->mem+d,c->mem+A(c,1),A(c,2)); ret(c,d); }
static void sh_memset(CPU *c,HLE *h){ (void)h; uint32_t d=A(c,0); memset(c->mem+d,(int)(A(c,1)&255),A(c,2)); ret(c,d); }
static void sh_strlen(CPU *c,HLE *h){ (void)h; ret(c,(uint32_t)strlen(cstr(c,A(c,0)))); }
static void sh_strcmp(CPU *c,HLE *h){ (void)h; int r=strcmp(cstr(c,A(c,0)),cstr(c,A(c,1))); ret(c,r==0?0: r>0?1:0xFFFFFFFFu); }
static void sh_strcpy(CPU *c,HLE *h){ (void)h; uint32_t d=A(c,0); strcpy((char*)c->mem+d,cstr(c,A(c,1))); ret(c,d); }
static void sh_strcat(CPU *c,HLE *h){ (void)h; uint32_t d=A(c,0); strcat((char*)c->mem+d,cstr(c,A(c,1))); ret(c,d); }
static void sh_gettimeofday(CPU *c,HLE *h){ h->clock_us+=100; uint32_t v[2]={(uint32_t)(h->clock_us/1000000),(uint32_t)(h->clock_us%1000000)}; if(A(c,0)) memcpy(c->mem+A(c,0),v,8); ret(c,0); }
static void sh_usleep(CPU *c,HLE *h){ uint32_t us=A(c,0); h->clock_us += us? us : 1000; ret(c,0); }
static void sh_time(CPU *c,HLE *h){ uint32_t t=(uint32_t)(h->clock_us/1000000); uint32_t p=A(c,0); if(p && p<=c->memsz-4) cpu_wr32(c,p,t); ret(c,t); }
static void sh_sched_yield(CPU *c,HLE *h){ h->clock_us+=1000; ret(c,0); }
static void sh_rand(CPU *c,HLE *h){ (void)h; ret(c,(uint32_t)rand()); }
static void sh_zero(CPU *c,HLE *h){ (void)h; ret(c,0); }
static void sh_exit(CPU *c,HLE *h){ (void)h; c->halt=1; }
static int32_t S32(uint32_t x){ return (int32_t)x; }
static void sh_divsi3(CPU *c,HLE *h){ (void)h; int32_t x=S32(A(c,0)),y=S32(A(c,1)); if(!y){ ret(c,0); return; } int64_t q=(int64_t)x/(int64_t)y; ret(c,(uint32_t)q); }
static void sh_modsi3(CPU *c,HLE *h){ (void)h; int32_t x=S32(A(c,0)),y=S32(A(c,1)); if(!y){ ret(c,0); return; } int64_t q=(int64_t)x/(int64_t)y; ret(c,(uint32_t)((int64_t)x-q*y)); }
static void sh_udivdi3(CPU *c,HLE *h){ (void)h; uint64_t x=((uint64_t)A(c,1)<<32)|A(c,0), y=((uint64_t)A(c,3)<<32)|A(c,2); uint64_t q= y? x/y : 0; c->r[1]=(uint32_t)(q>>32); ret(c,(uint32_t)q); }
static void sh_powf(CPU *c,HLE *h){ (void)h; float a,b; uint32_t x=A(c,0),y=A(c,1); memcpy(&a,&x,4); memcpy(&b,&y,4); float r=powf(a,b); uint32_t o; memcpy(&o,&r,4); ret(c,o); }
static void sh_asinf(CPU *c,HLE *h){ (void)h; float a; uint32_t x=A(c,0); memcpy(&a,&x,4); float r=asinf(a); uint32_t o; memcpy(&o,&r,4); ret(c,o); }
static void sh_unknown(CPU *c,HLE *h){ (void)h; ret(c,0); }
/* [UIAcceleration x/y/z] devuelve un double en r0:r1 (softfp). El resto de mensajes devuelven 0. */
static void sh_objc_msgSend(CPU *c,HLE *h){
  uint32_t sel=c->r[1];
  for(int i=0;i<3;i++) if(h->sel[i] && sel==h->sel[i]){ uint64_t u; memcpy(&u,&h->accel[i],8); c->r[0]=(uint32_t)u; c->r[1]=(uint32_t)(u>>32); return; }
  ret(c,0);
}
/* AudioUnitSetProperty(unit, prop, scope, element, data, size): guardamos el callback de render (23) y el formato (8) */
static void sh_AudioUnitSetProperty(CPU *c,HLE *h){
  uint32_t prop=A(c,1), data=A(c,4);
  if(prop==23 && data){ h->au_cb=cpu_rd32(c,data); h->au_ref=cpu_rd32(c,data+4); }
  else if(prop==8 && data){ uint64_t u; memcpy(&u,c->mem+data,8); memcpy(&h->au_rate,&u,8); h->au_bpf=cpu_rd32(c,data+24); h->au_ch=cpu_rd32(c,data+28); h->au_bits=cpu_rd32(c,data+32); }
  ret(c,0);
}

static const struct { const char *name; ShimFn fn; } TABLE[] = {
  {"sprintf",sh_sprintf},{"snprintf",sh_snprintf},{"printf",sh_printf},{"puts",sh_printf},
  {"fopen",sh_fopen},{"fread",sh_fread},{"fwrite",sh_fwrite},{"fclose",sh_fclose},{"fgets",sh_fgets},{"fgetc",sh_fgetc},{"feof",sh_feof},
  {"stat",sh_stat},{"statvfs",sh_statvfs},
  {"malloc",sh_malloc},{"realloc",sh_realloc},{"free",sh_free},
  {"memcpy",sh_memcpy},{"memset",sh_memset},{"strlen",sh_strlen},{"strcmp",sh_strcmp},{"strcpy",sh_strcpy},{"strcat",sh_strcat},
  {"gettimeofday",sh_gettimeofday},{"rand",sh_rand},
  {"time",sh_time},{"gmtime",sh_zero},{"srand",sh_zero},{"usleep",sh_usleep},{"sched_yield",sh_sched_yield},{"pthread_create",sh_zero},{"pthread_join",sh_zero},
  {"opendir",sh_zero},{"readdir",sh_zero},{"closedir",sh_zero},{"remove",sh_zero},{"rename",sh_zero},{"sync",sh_zero},{"close",sh_zero},
  {"exit",sh_exit},{"_divsi3",sh_divsi3},{"__divsi3",sh_divsi3},{"__modsi3",sh_modsi3},{"_modsi3",sh_modsi3},{"__udivdi3",sh_udivdi3},{"_udivdi3",sh_udivdi3},
  {"powf",sh_powf},{"asinf",sh_asinf},{"objc_msgSend",sh_objc_msgSend},{"AudioUnitSetProperty",sh_AudioUnitSetProperty},
};

static HLE *G;
static int stub_hook(CPU *c){
  uint32_t pc=c->r[15]; HLE *h=G;
  int idx=-1; for(unsigned i=0;i<NSTUBS;i++) if(STUBS[i].addr==pc){ idx=(int)i; break; }
  if(idx<0) return 0;
  if(h->trace) fprintf(h->trace,"%s %x %x %x %x %x %x\n",stubname[idx],c->r[0],c->r[1],c->r[2],c->r[3],c->r[13],c->r[14]);
  stubfn[idx](c,h);
  c->r[15]=c->r[14]&~1u;
  return 1;
}
void hle_init(CPU *c, HLE *h){
  G=h; h->heap=0x20000000u; h->clock_us=1700000000ull*1000000ull;
  h->sel[0]=cpu_rd32(c,0x3145a0); h->sel[1]=cpu_rd32(c,0x3145a4); h->sel[2]=cpu_rd32(c,0x3145a8);   /* selectores x,y,z de UIAcceleration */
  for(unsigned i=0;i<NSTUBS;i++){
    stubname[i]=STUBS[i].name; stubfn[i]=sh_unknown;
    for(unsigned k=0;k<sizeof TABLE/sizeof TABLE[0];k++) if(!strcmp(TABLE[k].name,STUBS[i].name)){ stubfn[i]=TABLE[k].fn; break; }
    cpu_set_hook(c,STUBS[i].addr,stub_hook);
  }
}
void hle_setup_paths(CPU *c, HLE *h){
  uint32_t STR=0x30000000u;
  strcpy((char*)c->mem+STR,h->root); strcpy((char*)c->mem+STR+0x1000,h->docs);
  cpu_wr32(c,0x30ea44,STR);                                   /* _BaseDir */
  uint32_t v=cpu_rd32(c,0x30e2a8); cpu_wr32(c,v,STR+0x1000);   /* directorio de Documents */
}