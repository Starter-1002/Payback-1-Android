/* armcore.h - intérprete de ARMv6 (modo ARM) para ejecutar el binario original de Payback sin emulador externo.
   Pensado para ser portable (Linux, Android NDK, iOS): C99, sin JIT, sin dependencias salvo libm. */
#ifndef ARMCORE_H
#define ARMCORE_H
#include <stdint.h>
#include <stddef.h>
#ifndef UNLIKELY
#define UNLIKELY(x) __builtin_expect(!!(x),0)
#endif
#ifndef LIKELY
#define LIKELY(x) __builtin_expect(!!(x),1)
#endif
typedef struct CPU CPU;
typedef int (*HookFn)(CPU*);          /* devuelve 1 si ha tratado la instruccion (pc ya actualizado) */
struct CPU {
  uint32_t r[16];                      /* r15 = direccion de la instruccion en curso */
  uint32_t N,Z,C,V;
  uint32_t s[32];                      /* registros VFP de simple precision (bits) */
  uint32_t fp_nzcv;                    /* indicadores de la ultima comparacion VFP */
  uint8_t *mem; uint32_t memsz;
  uint64_t icount; int halt;           /* halt: 0 en marcha, 1 parada pedida, 2 error, 3 fotograma listo, 5 retorno al anfitrion */
  uint32_t stop_pc;                    /* direccion centinela: al llegar a ella cpu_run devuelve el control con halt=5 */
  HookFn *hooks; uint32_t hook_lo, hook_span;
  void *user;
};
void cpu_run(CPU *c, uint64_t max_ins);
void cpu_set_hook(CPU *c, uint32_t addr, HookFn fn);
static inline uint32_t cpu_rd32(CPU *c, uint32_t a){ uint32_t v; __builtin_memcpy(&v,c->mem+a,4); return v; }
static inline void cpu_wr32(CPU *c, uint32_t a, uint32_t v){ __builtin_memcpy(c->mem+a,&v,4); }
#endif
