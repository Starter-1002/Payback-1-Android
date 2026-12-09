# Motor anfitrión

`payback_host` contiene el motor C99 que carga el ejecutable Mach-O de Payback, implementa el intérprete ARMv6, resuelve sus importaciones y expone una API independiente de la capa Android.

## Archivos

| Archivo | Responsabilidad |
|---|---|
| `engine.c`, `engine.h` | Creación del motor, ciclo de fotogramas, framebuffer, entrada y audio |
| `armcore.c`, `armcore.h` | Intérprete ARM en modo ARM |
| `hle.c`, `hle.h` | Implementaciones anfitrionas para las importaciones del ejecutable |
| `imports.inc` | Tabla de 69 direcciones de importación |
| `lifted/` | Rutinas ARM traducidas a C y cabecera de runtime |
| `main.c` | Programa anfitrión de pruebas por línea de comandos |
| `tests/` | Pruebas JNI y comparación de paridad |
| `android/` | Aplicación Android y puente JNI |

## API del motor

La interfaz pública se define en `engine.h`.

Las operaciones principales son:

- `engine_create()` y `engine_destroy()` para administrar la instancia.
- `engine_run_frame()` para avanzar hasta completar un fotograma.
- `engine_framebuffer()` y `engine_blit_rgba()` para acceder a la imagen.
- `engine_touch()` y `engine_set_accel()` para enviar controles.
- `engine_audio_rate()` y `engine_audio_render()` para consultar y obtener muestras de audio.

El framebuffer lógico tiene 480 × 320 píxeles. `EngineConfig` define la carpeta `Payback.app`, la carpeta de escritura, el uso de rutinas traducidas, la omisión de medios de streaming, la traza opcional y la inicialización del audio.

## Compilación del host de escritorio

Requisitos: compilador C compatible con C99, Make o CMake y biblioteca matemática del sistema.

Con Make:

```bash
make -C payback_host
```

El ejecutable resultante es `payback_host/payback_host`.

Con CMake:

```bash
cmake -S payback_host -B payback_host/build -DCMAKE_BUILD_TYPE=Release
cmake --build payback_host/build --parallel
```

## Ejecución

El ejecutable recibe la carpeta `Payback.app`, no el archivo `.ipa`:

```bash
./payback_host/payback_host \
  "/ruta/a/Payload/Payback.app" \
  --docs ./docs \
  --frames 150 \
  --lift \
  --skip-media \
  --save 150 \
  --out ./capturas
```

Opciones disponibles en `main.c`:

| Opción | Descripción |
|---|---|
| `--docs DIR` | Directorio de archivos de escritura del juego |
| `--frames N` | Número máximo de fotogramas a ejecutar |
| `--taps LISTA` | Toques en formato `fotograma,duración,x,y`, separados por punto y coma |
| `--save LISTA` | Fotogramas que se guardarán; acepta `all` |
| `--out DIR` | Directorio de salida de fotogramas |
| `--trace ARCHIVO` | Archivo de traza de llamadas |
| `--lift` | Activa las rutinas traducidas a C |
| `--skip-media` | Omite las rutas de apertura de vídeo/música de streaming configuradas |
| `--measure A,B` | Mide el intervalo de fotogramas indicado |
| `--accel X,Y,Z@FRAME` | Inyecta una lectura del acelerómetro |
| `--audio` | Inicializa y renderiza el audio |
| `--wav ARCHIVO` | Guarda la salida de audio en WAV |

Ejemplo de entrada táctil:

```bash
--taps "100,6,240,212;170,6,240,230"
```

El programa guarda los fotogramas brutos en RGB555. Para comparar dos ejecuciones, utilizá la misma configuración y secuencia de entrada.

## Aplicación Android

El proyecto Android está en `android/`. Abrí esa carpeta en Android Studio. La biblioteca compartida se compila desde `android/app/src/main/cpp/CMakeLists.txt`, que incorpora `payback_jni.c` junto con los archivos del motor y las rutinas traducidas.

La arquitectura y la configuración de la aplicación se describen en:

- [../docs/ARQUITECTURA.md](../docs/ARQUITECTURA.md)
- [../docs/COMPILACION_ANDROID.md](../docs/COMPILACION_ANDROID.md)
