/* engine.c - motor nativo: carga el Mach-O ARMv6 de Payback, simula las importaciones y ejecuta el juego fotograma a fotograma. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include "engine.h"
#include "armcore.h"
#include "hle.h"
#include "lifted/arm2c_rt.h"

void hdr_to16bit(Ctx*,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
void hdr_strongblur(Ctx*,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
void tmap_full_noclip(Ctx*,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);

#define MEMSZ   0x40000000u          /* 1 GiB de espacio de direcciones reservado (se confirma bajo demanda) */
#define RETADDR 0xE0000000u
#define FB_ADDR 0x3ab3ecu            /* _screen_buffers: 480x320 RGB555 */
#define STK     0x3f000000u
#define SCR     0x30002000u          /* memoria de trabajo para llamadas al juego (audio) */
#define ADDR_APPLE_INITAUDIO 0x2a90u   /* Apple_InitAudio: registra el callback de render (la llama el delegado de la app, no OrigMain) */
#define ADDR_ACCEL_DELEGATE 0x2120u  /* -[PaybackAppDelegate accelerometer:didAccelerate:] */

struct Engine {
  CPU cpu; HLE hle; uint8_t *mem; EngineConfig cfg;
  char *app_dir, *docs_dir; int valid[5]; int frames; int finished;
};

/* ---- ganchos ---- */
static int hook_drawview(CPU *c){            /* HW_DrawView: el fotograma esta listo */
  Engine *e=c->user; e->frames++; e->hle.frames=e->frames; e->hle.clock_us+=33333;
  c->r[0]=0; c->r[15]=c->r[14]&~1u; c->halt=3;
  return 1;
}
static int hook_skip(CPU *c){ c->r[0]=0; c->r[15]=c->r[14]&~1u; return 1; }
#define LIFT_HOOK(NAME) static int hook_##NAME(CPU *c){ Ctx x={c->mem,NULL,0,0}; NAME(&x,c->r[0],c->r[1],c->r[2],c->r[3],c->r[13],c->r[14]); c->r[15]=c->r[14]&~1u; return 1; }
LIFT_HOOK(hdr_to16bit) LIFT_HOOK(hdr_strongblur) LIFT_HOOK(tmap_full_noclip)

static int load_macho(const char *path, uint8_t *mem){
  FILE *f=fopen(path,"rb"); if(!f){ perror(path); return -1; }
  fseek(f,0,SEEK_END); long n=ftell(f); fseek(f,0,SEEK_SET); uint8_t *d=malloc(n);
  if(!d || fread(d,1,n,f)!=(size_t)n){ fclose(f); free(d); return -1; } fclose(f);
  uint32_t magic,ncmds; memcpy(&magic,d,4); memcpy(&ncmds,d+16,4);
  if(magic!=0xfeedface){ fprintf(stderr,"%s no es un Mach-O de 32 bits\n",path); free(d); return -1; }
  uint8_t *p=d+28;
  for(uint32_t i=0;i<ncmds;i++){
    uint32_t cmd,sz; memcpy(&cmd,p,4); memcpy(&sz,p+4,4);
    if(cmd==1){ uint32_t vmaddr,vmsize,fileoff,filesize; memcpy(&vmaddr,p+24,4); memcpy(&vmsize,p+28,4); memcpy(&fileoff,p+32,4); memcpy(&filesize,p+36,4);
      if(vmaddr+vmsize>MEMSZ){ fprintf(stderr,"segmento fuera del espacio reservado\n"); free(d); return -1; }
      if(filesize) memcpy(mem+vmaddr,d+fileoff,filesize); }
    p+=sz;
  }
  free(d); return 0;
}

static int call_guest(Engine *e, uint32_t addr, const uint32_t *args, int n, uint32_t *result);
Engine *engine_create(const EngineConfig *cfg){
  Engine *e=calloc(1,sizeof *e); if(!e) return NULL;
  e->cfg=*cfg; e->app_dir=strdup(cfg->app_dir); e->docs_dir=strdup(cfg->docs_dir);
  e->mem=mmap(NULL,MEMSZ,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANONYMOUS|MAP_NORESERVE,-1,0);
  if(e->mem==MAP_FAILED){ perror("mmap"); free(e); return NULL; }
  char exe[1100]; snprintf(exe,sizeof exe,"%s/Payback",e->app_dir);
  if(load_macho(exe,e->mem)){ munmap(e->mem,MEMSZ); free(e); return NULL; }
  e->cpu.mem=e->mem; e->cpu.memsz=MEMSZ; e->cpu.user=e; e->cpu.stop_pc=RETADDR;
  e->hle.root=e->app_dir; e->hle.docs=e->docs_dir; e->hle.nframes=1<<30;
  if(cfg->trace_path) e->hle.trace=fopen(cfg->trace_path,"w");
  CPU *c=&e->cpu;
  hle_init(c,&e->hle); hle_setup_paths(c,&e->hle);
  cpu_wr32(c,0x30e9ec,0);
  cpu_set_hook(c,0x72828,hook_skip); cpu_set_hook(c,0x729e4,hook_skip); cpu_set_hook(c,0x96028,hook_skip);   /* MOD_Stop, MOD_SetVolume, MMU_Hack */
  if(cfg->skip_media){ cpu_set_hook(c,0x1fb28,hook_skip); cpu_set_hook(c,0x1f598,hook_skip); }               /* AMV_Stream_Open, AMA_Open */
  cpu_set_hook(c,0x2630,hook_drawview);                                                                      /* HW_DrawView */
  if(cfg->use_lifted){ cpu_set_hook(c,0x6efb8,hook_hdr_to16bit); cpu_set_hook(c,0x70694,hook_hdr_strongblur); cpu_set_hook(c,0x31cb8,hook_tmap_full_noclip); }
  c->r[13]=STK+0x7f0000; c->r[14]=RETADDR; c->r[15]=0xd16f0;                                                 /* OrigMain */
  if(cfg->enable_audio) call_guest(e,ADDR_APPLE_INITAUDIO,NULL,0,NULL);
  return e;
}
void engine_destroy(Engine *e){
  if(!e) return;
  if(e->hle.trace) fclose(e->hle.trace);
  munmap(e->mem,MEMSZ); free(e->app_dir); free(e->docs_dir); free(e);
}
int engine_run_frame(Engine *e){
  CPU *c=&e->cpu; if(e->finished) return 0;
  c->halt=0;
  for(;;){
    cpu_run(c,50000000);
    if(c->halt==3) return 1;
    if(c->halt==2) return -1;
    if(c->halt==1 || c->halt==5){ e->finished=1; return 0; }
  }
}
int engine_frame_count(const Engine *e){ return e->frames; }
uint64_t engine_icount(const Engine *e){ return e->cpu.icount; }
uint32_t engine_peek32(const Engine *e, uint32_t addr){ uint32_t v=0; if(addr<=MEMSZ-4) memcpy(&v,e->mem+addr,4); return v; }
const uint16_t *engine_framebuffer(const Engine *e){ return (const uint16_t*)(e->mem+FB_ADDR); }

static uint32_t lut_r[32], lut_g[32], lut_b[32];
static int lut_inited = 0;
static inline void init_blit_lut(void){
  if(lut_inited) return;
  for(int i=0; i<32; i++){
    uint32_t v = (uint32_t)((i<<3)|(i>>2));
    lut_r[i] = v;
    lut_g[i] = v << 8;
    lut_b[i] = v << 16;
  }
  lut_inited = 1;
}

void engine_blit_rgba(const Engine *e, uint32_t *dst){
  if(UNLIKELY(!lut_inited)) init_blit_lut();
  const uint16_t *s=engine_framebuffer(e);
  int count = ENGINE_WIDTH * ENGINE_HEIGHT;
  for(int i=0; i<count; i+=4){
    uint32_t v0=s[i],   r0=lut_r[(v0>>10)&31], g0=lut_g[(v0>>5)&31], b0=lut_b[v0&31];
    uint32_t v1=s[i+1], r1=lut_r[(v1>>10)&31], g1=lut_g[(v1>>5)&31], b1=lut_b[v1&31];
    uint32_t v2=s[i+2], r2=lut_r[(v2>>10)&31], g2=lut_g[(v2>>5)&31], b2=lut_b[v2&31];
    uint32_t v3=s[i+3], r3=lut_r[(v3>>10)&31], g3=lut_g[(v3>>5)&31], b3=lut_b[v3&31];
    dst[i]   = r0 | g0 | b0 | 0xFF000000u;
    dst[i+1] = r1 | g1 | b1 | 0xFF000000u;
    dst[i+2] = r2 | g2 | b2 | 0xFF000000u;
    dst[i+3] = r3 | g3 | b3 | 0xFF000000u;
  }
}

/* ---- entrada ---- */
void engine_touch(Engine *e, int slot, int down, int x, int y){
  CPU *c=&e->cpu; if(slot<0||slot>4) return;
  uint32_t ax=cpu_rd32(c,0x3143f4), ay=cpu_rd32(c,0x3143f8);
  e->valid[slot]=down? 1:0; int n=0; for(int i=0;i<5;i++) n+=e->valid[i];
  if(down){ cpu_wr32(c,ax+4*slot,(uint32_t)x); cpu_wr32(c,ay+4*slot,(uint32_t)y); c->mem[0x3143cd+slot]=1;
            cpu_wr32(c,0x3143e4,1); cpu_wr32(c,0x3143ec,(uint32_t)x); cpu_wr32(c,0x3143e8,(uint32_t)y); }
  else    { c->mem[0x3143cd+slot]=0; }
  cpu_wr32(c,0x3143d4,(uint32_t)n); cpu_wr32(c,0x3143e0,n? 1:0);
}

/* ---- llamadas del anfitrion al codigo del juego (entre fotogramas) ---- */
typedef struct { uint32_t r[16],N,Z,C,V,s[32],fp; } Saved;
static void save(CPU *c,Saved *s){ memcpy(s->r,c->r,sizeof s->r); s->N=c->N;s->Z=c->Z;s->C=c->C;s->V=c->V; memcpy(s->s,c->s,sizeof s->s); s->fp=c->fp_nzcv; }
static void restore(CPU *c,const Saved *s){ memcpy(c->r,s->r,sizeof s->r); c->N=s->N;c->Z=s->Z;c->C=s->C;c->V=s->V; memcpy(c->s,s->s,sizeof s->s); c->fp_nzcv=s->fp; }
static int call_guest(Engine *e, uint32_t addr, const uint32_t *args, int n, uint32_t *result){
  CPU *c=&e->cpu; Saved sv; save(c,&sv); int old_halt=c->halt; c->halt=0;
  uint32_t sp=(sv.r[13]-512)&~7u;
  for(int i=0;i<n;i++){ if(i<4) c->r[i]=args[i]; else cpu_wr32(c,sp+4*(i-4),args[i]); }
  c->r[13]=sp; c->r[14]=RETADDR; c->r[15]=addr;
  uint64_t guard=0; int ok=1;
  while(!c->halt){ cpu_run(c,200000); if(++guard>500){ ok=0; break; } }
  if(c->halt!=5) ok=0;                           /* 5 = la funcion volvio al anfitrion */
  if(result) *result=c->r[0];
  restore(c,&sv); c->halt=0; (void)old_halt;
  return ok;
}
void engine_set_accel(Engine *e, double x, double y, double z){
  e->hle.accel[0]=x; e->hle.accel[1]=y; e->hle.accel[2]=z;
  uint32_t args[4]={0,0,0,1};                   /* self, _cmd, accelerometer, acceleration (objeto simulado) */
  call_guest(e,ADDR_ACCEL_DELEGATE,args,4,NULL);
}

/* ---- audio ---- */
int engine_audio_rate(const Engine *e){ return e->hle.au_cb? (int)(e->hle.au_rate+0.5) : 0; }
int engine_audio_render(Engine *e, int16_t *out, int nframes){
  HLE *h=&e->hle; CPU *c=&e->cpu; if(!h->au_cb || nframes<=0 || nframes>4096) return 0;
  uint32_t ch= h->au_ch? h->au_ch : 2, bytes=(uint32_t)nframes*(h->au_bpf? h->au_bpf : 4);
  cpu_wr32(c,SCR,1); cpu_wr32(c,SCR+4,ch); cpu_wr32(c,SCR+8,bytes); cpu_wr32(c,SCR+12,SCR+0x1000);   /* AudioBufferList con 1 buffer */
  memset(c->mem+SCR+0x40,0,0x40); memset(c->mem+SCR+0x1000,0,bytes);
  uint32_t args[6]={h->au_ref,SCR+0x40,SCR+0x50,0,(uint32_t)nframes,SCR};
  int ok=call_guest(e,h->au_cb,args,6,NULL); if(!ok) return 0;
  const int16_t *src=(const int16_t*)(c->mem+SCR+0x1000);
  for(int i=0;i<nframes;i++){ if(ch>=2){ out[2*i]=src[ch*i]; out[2*i+1]=src[ch*i+1]; } else { out[2*i]=out[2*i+1]=src[i]; } }
  return nframes;
}
