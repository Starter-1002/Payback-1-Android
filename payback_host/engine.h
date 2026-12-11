/* engine.h - API del motor nativo de Payback (binario ARMv6 original + datos del IPA del usuario).
   Un solo hilo: el anfitrion (Android, iOS, PC) llama a engine_run_frame() a ~30 Hz y entre llamadas inyecta entrada y pide audio. */
#ifndef PAYBACK_ENGINE_API_H
#define PAYBACK_ENGINE_API_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct Engine Engine;
#define ENGINE_WIDTH 480
#define ENGINE_HEIGHT 320
#define ENGINE_FPS 30                 /* ritmo logico del juego (reloj virtual: 2 x 16,7 ms por fotograma) */

typedef struct {
  const char *app_dir;                /* carpeta Payback.app extraida del IPA (contiene Payback y Data/) */
  const char *docs_dir;               /* carpeta de escritura para perfiles y ajustes (debe existir) */
  int use_lifted;                     /* 1 = usar las rutinas traducidas a C (recomendado) */
  int skip_media;                     /* 1 = no abrir video ni musica de streaming (hasta que haya hilos/decodificador) */
  const char *trace_path;             /* opcional: traza de llamadas al sistema (depuracion) */
  int enable_audio;                   /* 1 = inicializar el audio del juego (necesario para engine_audio_render) */
} EngineConfig;

Engine *engine_create(const EngineConfig *cfg);        /* NULL si falla (mensaje por stderr) */
void    engine_destroy(Engine *e);
/* Ejecuta el juego hasta que termina un fotograma. Devuelve 1 = fotograma listo, 0 = el juego ha terminado, <0 = error. */
int     engine_run_frame(Engine *e);
int     engine_frame_count(const Engine *e);
/* Framebuffer 480x320 RGB555 (uint16 little-endian), valido hasta la siguiente llamada a engine_run_frame */
const uint16_t *engine_framebuffer(const Engine *e);
/* Convierte el fotograma a RGBA8888 (bytes R,G,B,A); dst debe tener 480*320 uint32 */
void    engine_blit_rgba(const Engine *e, uint32_t *dst);
/* Entrada. Coordenadas de pantalla 480x320 (apaisado). slot 0..4. */
void    engine_touch(Engine *e, int slot, int down, int x, int y);
void    engine_set_accel(Engine *e, double x, double y, double z);   /* unidades de UIAcceleration (g) */
/* Audio: pide n fotogramas de audio estéreo int16 al mezclador del juego. Devuelve el nº de muestras escritas (0 si el juego aun no abrio audio). */
int     engine_audio_render(Engine *e, int16_t *out, int nframes);
int     engine_audio_rate(const Engine *e);                           /* Hz (0 si aun no hay audio) */
uint32_t engine_peek32(const Engine *e, uint32_t addr);               /* lectura de memoria del juego (depuracion y pruebas) */
uint64_t engine_icount(const Engine *e);                              /* instrucciones ARM interpretadas hasta ahora */
#ifdef __cplusplus
}
#endif
#endif
