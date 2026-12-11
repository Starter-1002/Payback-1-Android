/* arm2c_rt.h - entorno de ejecucion de las rutinas generadas por arm2c.py.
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
