# Pruebas y herramientas

Este repositorio contiene herramientas auxiliares para inspeccionar el ejecutable, ejecutar una referencia con Unicorn, capturar fotogramas, medir rendimiento y comparar el motor nativo con la referencia.

## Requisitos para las herramientas Python

Desde `payback_tools/` instalá las dependencias:

```bash
python3 -m pip install -r requirements.txt
```

El entorno necesita Python 3 y los paquetes Unicorn, Capstone, NumPy y Pillow. Algunas pruebas también necesitan un compilador C disponible en el sistema.

La mayoría de los scripts que ejecutan o analizan el juego necesitan que `PAYBACK_ROOT` señale a la carpeta extraída `Payback.app`, que debe contener el archivo `Payback` y el directorio `Data/`.

Ejemplo:

```bash
export PAYBACK_ROOT="/ruta/a/Payload/Payback.app"
```

## Herramientas principales

| Archivo | Función |
|---|---|
| `emu.py` | Arnés de referencia con Unicorn para ejecutar el Mach-O ARM en modo ARM |
| `ref_run.py` | Ejecuta una secuencia de referencia y puede guardar trazas y fotogramas |
| `boot_game.py` | Arranca el bucle principal y captura el framebuffer |
| `play_input.py` | Inyecta secuencias de toques durante la ejecución de referencia |
| `armdis.py` | Desensambla código ARM y muestra símbolos e importaciones |
| `arm2c.py` | Traduce rutinas ARM seleccionadas a C |
| `validate_lift.py` | Compara el resultado de rutinas traducidas con la ejecución de referencia |
| `render_map.py` | Renderiza mapas a partir de los datos del paquete del juego |
| `measure_frames.py` | Mide instrucciones y duración de fotogramas |
| `profile_frames.py` | Perfilado de funciones durante fotogramas seleccionados |
| `slice_profile.py`, `slice_profile_game.py` | Análisis de perfiles por segmentos de ejecución |
| `timing_test.py`, `bench.py`, `ubench_unicorn.py` | Pruebas de rendimiento |
| `where_stuck.py` | Inspección de la posición de ejecución cuando se detiene el avance |
| `run_loadmap.py` | Ejecuta la rutina de carga de mapas en el entorno de referencia |
| `render_frame.py` | Herramienta conservada para pruebas de renderizado de fotogramas |

Los archivos `ii.txt` y `syms.txt` contienen la tabla de importaciones y los símbolos utilizados por las herramientas de análisis. El directorio `lifted/` contiene el runtime y las rutinas generadas que también utiliza el motor nativo.

## Prueba de paridad

El script `payback_host/tests/run_parity.sh` compila el host nativo y compara trazas de llamadas y fotogramas guardados frente a la referencia de Unicorn.

Desde la raíz del repositorio:

```bash
PAYBACK_ROOT="/ruta/a/Payload/Payback.app" \
    ./payback_host/tests/run_parity.sh
```

El script necesita `make`, un compilador C, Python y las dependencias indicadas. Los resultados temporales se escriben bajo `/tmp/parity` y `/tmp/payback_docs`.

La prueba utiliza una secuencia de entradas táctiles y compara los modos de intérprete y de rutinas traducidas. Una salida correcta informa que las trazas y los fotogramas seleccionados coinciden.

## Ejecutable anfitrión para escritorio

El directorio `payback_host/` también incluye un ejecutable de línea de comandos para probar el motor sin la actividad Android. Las instrucciones están en [../payback_host/README.md](../payback_host/README.md).

## Decodificador AMA

En la raíz del repositorio, `ama2wav.c` convierte un archivo `.ama` a WAV.

Compilación:

```bash
cc -O2 -o ama2wav ama2wav.c -lm
```

Uso:

```bash
./ama2wav entrada.ama salida.wav
```

El programa muestra información del flujo de audio, incluida la frecuencia, el número de canales y las muestras decodificadas.

## Capturas y datos de fotogramas

- `frames/*.png`: capturas visuales de fotogramas seleccionados.
- `frames/*.npy`: matrices NumPy asociadas a esas capturas.
- `payback_tools/play_*.png`: imágenes auxiliares de ejecuciones y análisis.
- `atlas_texturas_cubo.png`, `mapa_0.png` y `mapa_2.png`: datos visuales de texturas y mapas.

No reemplaces los datos de referencia al actualizar una captura; guardá las nuevas salidas con nombres distintos para que puedan compararse.
