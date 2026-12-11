#ifndef HLE_H
#define HLE_H
#include "armcore.h"
typedef struct {
  const char *root;      /* carpeta Payback.app (contiene Data/) */
  const char *docs;      /* carpeta de escritura (perfiles, .ini) */
  FILE *trace;           /* traza opcional de llamadas al sistema */
  uint32_t heap;         /* siguiente direccion libre del montón simulado */
  uint64_t clock_us;     /* reloj virtual */
  int frames, nframes;   /* fotogramas completados / objetivo */
  double accel[3];       /* valores que devolvera [UIAcceleration x/y/z] */
  uint32_t sel[3];       /* selectores x, y, z (leidos del binario) */
  uint32_t au_cb, au_ref;                          /* callback de audio registrado por el juego (AudioUnit) */
  double au_rate; uint32_t au_ch, au_bits, au_bpf; /* formato de flujo (ASBD) */
} HLE;
void hle_init(CPU *c, HLE *h);               /* engancha los stubs de importacion */
void hle_setup_paths(CPU *c, HLE *h);        /* escribe en memoria las rutas base y de Documents */
#endif
