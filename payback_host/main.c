/* main.c - programa de pruebas del motor nativo (linea de ordenes). Usa solo la API de engine.h, igual que lo hara la capa de Android/iOS.
   Reproduce un guion de toques, guarda fotogramas en bruto (RGB555) y mide el rendimiento. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#include <sys/stat.h>
#include "engine.h"

typedef struct { int f0,dur,x,y; } Tap;
static Tap taps[64]; static int ntaps;
static int savef[256], nsave, save_all;
static double now_s(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec/1e9; }

int main(int argc,char **argv){
  if(argc<2){ fprintf(stderr,"uso: %s <carpeta Payback.app> [--docs dir] [--frames N] [--taps f,dur,x,y;...] [--save f1,f2|all] [--out dir]\n"
    "          [--trace fichero] [--lift] [--skip-media] [--measure a,b] [--accel x,y,z@frame] [--audio] [--wav fichero]\n",argv[0]); return 1; }
  EngineConfig cfg={argv[1],"./docs",0,0,NULL,0}; int nframes=150, ma=0, mb=0, audio=0, acc_f=-1; double ax=0,ay=0,az=0; char out[512]=".";
  for(int i=2;i<argc;i++){
    if(!strcmp(argv[i],"--docs")&&i+1<argc) cfg.docs_dir=argv[++i];
    else if(!strcmp(argv[i],"--frames")&&i+1<argc) nframes=atoi(argv[++i]);
    else if(!strcmp(argv[i],"--taps")&&i+1<argc){ char b[1024]; strncpy(b,argv[++i],1023); b[1023]=0;
      for(char *t=strtok(b,";"); t&&ntaps<64; t=strtok(NULL,";")){ Tap *k=&taps[ntaps]; if(sscanf(t,"%d,%d,%d,%d",&k->f0,&k->dur,&k->x,&k->y)==4) ntaps++; } }
    else if(!strcmp(argv[i],"--save")&&i+1<argc){ char b[1024]; strncpy(b,argv[++i],1023); b[1023]=0; if(!strcmp(b,"all")) save_all=1; else for(char *t=strtok(b,",");t&&nsave<256;t=strtok(NULL,",")) savef[nsave++]=atoi(t); }
    else if(!strcmp(argv[i],"--out")&&i+1<argc) snprintf(out,sizeof out,"%s",argv[++i]);
    else if(!strcmp(argv[i],"--trace")&&i+1<argc) cfg.trace_path=argv[++i];
    else if(!strcmp(argv[i],"--lift")) cfg.use_lifted=1;
    else if(!strcmp(argv[i],"--skip-media")) cfg.skip_media=1;
    else if(!strcmp(argv[i],"--measure")&&i+1<argc) sscanf(argv[++i],"%d,%d",&ma,&mb);
    else if(!strcmp(argv[i],"--audio")){ audio=1; cfg.enable_audio=1; }
    else if(!strcmp(argv[i],"--accel")&&i+1<argc) sscanf(argv[++i],"%lf,%lf,%lf@%d",&ax,&ay,&az,&acc_f);
  }
  mkdir(cfg.docs_dir,0777); mkdir(out,0777);
  Engine *e=engine_create(&cfg); if(!e) return 1;
  double *ts=calloc((size_t)nframes+2,sizeof *ts); uint64_t *ic=calloc((size_t)nframes+2,sizeof *ic);
  long audio_nonzero=0, audio_total=0; int16_t abuf[2*1470]; FILE *wav=NULL; const char *wavpath=NULL;
  for(int i=2;i<argc;i++) if(!strcmp(argv[i],"--wav")&&i+1<argc) wavpath=argv[i+1];
  if(wavpath){ wav=fopen(wavpath,"wb"); if(wav){ unsigned char h[44]={0}; fwrite(h,1,44,wav); } } double t0=now_s(); int rc=0, f=0;
  while(f<nframes){
    int r=engine_run_frame(e); if(r<=0){ fprintf(stderr,"el juego termino o fallo (r=%d) en el fotograma %d\n",r,f); rc= r<0? 2:0; break; }
    f=engine_frame_count(e); ts[f]=now_s(); ic[f]=engine_icount(e);
    for(int i=0;i<ntaps;i++){ if(f==taps[i].f0) engine_touch(e,0,1,taps[i].x,taps[i].y); if(f==taps[i].f0+taps[i].dur) engine_touch(e,0,0,0,0); }
    if(f==acc_f){
      float b[3],a2[3]; uint32_t u; for(int k=0;k<3;k++){ u=engine_peek32(e,0x30ea6c-4*k); memcpy(&b[k],&u,4); }
      engine_set_accel(e,ax,ay,az);
      for(int k=0;k<3;k++){ u=engine_peek32(e,0x30ea6c-4*k); memcpy(&a2[k],&u,4); }
      fprintf(stderr,"acelerometro @%d: antes (%.4f, %.4f, %.4f) -> despues (%.4f, %.4f, %.4f)  [entrada %.2f, %.2f, %.2f]\n",f,b[0],b[1],b[2],a2[0],a2[1],a2[2],ax,ay,az);
    }
    int sv=save_all||f==nframes; for(int i=0;i<nsave&&!sv;i++) sv=(savef[i]==f);
    if(sv){ char p[600]; snprintf(p,sizeof p,"%s/frame_%03d.raw",out,f); FILE *o=fopen(p,"wb"); if(o){ fwrite(engine_framebuffer(e),1,ENGINE_WIDTH*ENGINE_HEIGHT*2,o); fclose(o); } }
    if(audio){ int n=engine_audio_render(e,abuf,1470); for(int i=0;i<2*n;i++) audio_nonzero+= abuf[i]!=0; audio_total+=2*n; if(wav&&n) fwrite(abuf,2,2*(size_t)n,wav); }
  }
  double dt=now_s()-t0;
  fprintf(stderr,"fotogramas: %d | instrucciones ARM interpretadas: %.1f M | %.2f s | %.0f MIPS | %.1f ms/fotograma | modo %s\n",
          f,engine_icount(e)/1e6,dt,engine_icount(e)/dt/1e6,f? dt*1000.0/f:0.0,cfg.use_lifted?"con rutinas traducidas":"solo interprete");
  if(mb>ma && f>=mb){ double d=ts[mb]-ts[ma]; double ins=(double)(ic[mb]-ic[ma])/(mb-ma);
    fprintf(stderr,"medida fotogramas %d-%d: %.2f ms/fotograma | %.2f M instrucciones interpretadas por fotograma | %.0f MIPS\n",ma,mb,d*1000.0/(mb-ma),ins/1e6,ins*(mb-ma)/d/1e6); }
  if(wav){ uint32_t db=(uint32_t)(audio_total*2), rate=(uint32_t)engine_audio_rate(e), br=rate*4, riff=36+db; unsigned char h[44]; memcpy(h,"RIFF",4); memcpy(h+4,&riff,4); memcpy(h+8,"WAVEfmt ",8);
    uint32_t v=16; memcpy(h+16,&v,4); uint16_t s=1; memcpy(h+20,&s,2); s=2; memcpy(h+22,&s,2); memcpy(h+24,&rate,4); memcpy(h+28,&br,4); s=4; memcpy(h+32,&s,2); s=16; memcpy(h+34,&s,2); memcpy(h+36,"data",4); memcpy(h+40,&db,4);
    fseek(wav,0,SEEK_SET); fwrite(h,1,44,wav); fclose(wav); }
  if(audio) fprintf(stderr,"audio: %d Hz | muestras pedidas %ld | no nulas %ld\n",engine_audio_rate(e),audio_total,audio_nonzero);
  engine_destroy(e); return rc;
}
