# Herramientas del análisis de Payback (IPA iOS 2.1)

Requisitos: Python 3, `pip install unicorn capstone pillow numpy lief`, gcc. Variables: `PAYBACK_ROOT` = carpeta `Payback.app` extraída del IPA.
`ii.txt` y `syms.txt` salen de `radare2` (`ii`) y de `llvm-nm -n` sobre el ejecutable.

| Fichero | Para qué sirve |
|---|---|
| `render_map.py` | Dibuja las texturas de cubo y vistas cenitales de los mapas (sin emulador) |
| `../ama2wav.c` | Decodificador del audio `.ama` a WAV |
| `armdis.py` | Desensamblador anotado (símbolos, literales, importaciones) |
| `emu.py` | Arnés Unicorn: carga el Mach-O y simula libc, ficheros, reloj, VFP |
| `run_loadmap.py` | Carga los `.dat` y ejecuta `LoadMap(n)` |
| `boot_game.py` | Arranca `OrigMain` y captura fotogramas |
| `play_input.py` | Juego con toques simulados (`TAPS`), perfil por rutinas (`PROF=a,b`) |
| `arm2c.py` | Traductor ARM→C de rutinas hoja (ver informe, Anexo G) |
| `ref_run.py` | Referencia de Unicorn para comparar con el motor nativo (trazas y fotogramas), ver `../payback_host/tests/run_parity.sh` |
| `validate_lift.py` | Compara el C generado con el emulador, bit a bit |
| `lifted/` | C generado (`hdr_to16bit`, `hdr_strongblur`, `tmap_full_noclip`), `arm2c_rt.h` y bibliotecas `.so` |
| `profile_frames.py`, `slice_profile*.py`, `measure_frames.py`, `timing_test.py`, `bench.py`, `ubench_unicorn.py`, `where_stuck.py` | Medidas de rendimiento y depuración |
| `render_frame.py` | Intento anterior de renderizar un fotograma sin pasar por el menú (no funciona, se conserva como referencia) |

Orden de uso típico: ver informe `Payback_IPA_Analisis_y_Viabilidad.md`.
Regenerar una rutina: `cd lifted && python3 ../arm2c.py 6efb8 6fbbc hdr_to16bit .`
Nota: en `/tmp/payback_docs` el juego guarda sus perfiles; bórrala para repetir el flujo de primera ejecución.
