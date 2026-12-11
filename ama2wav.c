// ama2wav: decoder del codec .ama de Payback (Apex Designs), reconstruido del desensamblado
// (AMA_ReadBits / AMA_DecodeMono / AMA_DecodeStereo en el binario ARMv6).
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

static const uint8_t *buf; static size_t nwords, wpos;   // palabras de 32 bits little-endian, bits MSB primero
static uint32_t acc; static int avail;                    // acc alineado a la izquierda
static uint32_t nextword(void){ if(wpos>=nwords) {wpos++; return 0;} const uint8_t*p=buf+4*wpos++; return p[0]|p[1]<<8|p[2]<<16|(uint32_t)p[3]<<24; }
static uint32_t getbits(int n){            // 1..32
  uint32_t out=0;
  if(avail>=n){ out = n==32? acc : acc>>(32-n); acc = n==32?0:acc<<n; avail-=n; return out; }
  int k=n-avail;
  out = avail? (acc>>(32-avail))<<k : 0;
  uint32_t w=nextword();
  out |= k==32? w : w>>(32-k);
  acc = k==32?0:w<<k; avail=32-k;
  return out;
}
static const uint8_t L1[3]={0,1,28}, L2[7]={2,27,3,26,4,25,5}, L3[7]={24,6,23,7,22,8,21};
static int getval(void){
  uint32_t c=getbits(2); if(c!=3) return L1[c];
  c=getbits(3); if(c!=7) return L2[c];
  c=getbits(3); if(c!=7) return L3[c];
  return getbits(4)+9;
}
static inline int clamp(int v){ return v>=32768?32767: v<-32768?-32768:v; }
static void w32(FILE*f,uint32_t v){fwrite(&v,4,1,f);} static void w16(FILE*f,uint16_t v){fwrite(&v,2,1,f);}

int main(int argc,char**argv){
  if(argc<3){fprintf(stderr,"uso: %s in.ama out.wav\n",argv[0]);return 1;}
  FILE*f=fopen(argv[1],"rb"); if(!f){perror("open");return 1;}
  fseek(f,0,SEEK_END); size_t sz=ftell(f); fseek(f,0,SEEK_SET);
  uint8_t*m=malloc(sz+8); memset(m,0,sz+8); if(fread(m,1,sz,f)!=sz) return 1; fclose(f);
  buf=m; nwords=sz/4; wpos=0; acc=0; avail=0;
  uint32_t magic=getbits(32); if(magic!=0x4b8e76d4){fprintf(stderr,"magia invalida %08x\n",magic);return 2;}
  uint32_t ver=getbits(16); int ch=getbits(8)+1; uint32_t rate=getbits(24); uint32_t len=getbits(32);
  fprintf(stderr,"ver=%u canales=%d rate=%u muestras=%u (%.2f s)\n",ver,ch,rate,len,(double)len/rate);
  int16_t*out=malloc((size_t)len*ch*2);
  int p0=0,p1=0,i0=0,i1=0;
  for(uint32_t n=0;n<len;n++){
    i0+=getval(); if(i0>14) i0-=29;
    p0 += (i0>=0?1:-1)*(i0*i0<<6);
    if(ch==2){
      i1+=getval(); if(i1>14) i1-=29;
      p1 += (i1>=0?1:-1)*(i1*i1<<6);
      out[2*n]=clamp(p0+p1); out[2*n+1]=clamp(p0-p1);
    } else { p0=clamp(p0); out[n]=p0; }
  }
  size_t used_bits=(wpos*32)-avail; 
  fprintf(stderr,"bits usados=%zu bytes=%zu / fichero=%zu (resto %ld bytes)\n",used_bits,used_bits/8,sz,(long)sz-(long)(used_bits/8));
  int mx=0; double e=0; for(size_t i=0;i<(size_t)len*ch;i++){int a=abs(out[i]); if(a>mx)mx=a; e+=(double)out[i]*out[i];}
  fprintf(stderr,"pico=%d rms=%.1f\n",mx,sqrt(e/((double)len*ch)));
  FILE*o=fopen(argv[2],"wb"); uint32_t db=len*ch*2;
  fwrite("RIFF",1,4,o); w32(o,36+db); fwrite("WAVEfmt ",1,8,o); w32(o,16); w16(o,1); w16(o,ch); w32(o,rate); w32(o,rate*ch*2); w16(o,ch*2); w16(o,16);
  fwrite("data",1,4,o); w32(o,db); fwrite(out,1,db,o); fclose(o); return 0; }
