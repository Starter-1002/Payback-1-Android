# Arquitectura

## Vista general

La aplicación Android y el motor nativo están separados por una interfaz JNI. `MainActivity` gestiona el ciclo de vida, la pantalla, los eventos del usuario, los sensores y el dispositivo de audio. La biblioteca `libpayback_engine.so` contiene el motor y el puente JNI.

```text
┌──────────────────────────────────────────────┐
│ Android: MainActivity                        │
│                                              │
│ SurfaceView · MotionEvent · SensorManager    │
│ AudioTrack · almacenamiento privado          │
└──────────────────────┬───────────────────────┘
                       │ llamadas JNI
┌──────────────────────▼───────────────────────┐
│ libpayback_engine.so                          │
│ payback_jni.c                                 │
│                                              │
│ engine.h / engine.c                           │
│ ├── armcore.c       Intérprete ARMv6          │
│ ├── hle.c           Importaciones simuladas   │
│ └── lifted/         Rutinas traducidas a C    │
└──────────────────────┬───────────────────────┘
                       │ carga y ejecución
┌──────────────────────▼───────────────────────┐
│ Payback.app importado                         │
│ Payback (Mach-O) · Data/ · archivos del juego │
└──────────────────────────────────────────────┘
```

## 1. Capa Android

Archivo principal:

```text
payback_host/android/app/src/main/java/com/example/payback/MainActivity.java
```

`MainActivity` realiza estas tareas:

- Crea un `SurfaceView` en orientación horizontal.
- Comprueba si el ejecutable `files/Payback.app/Payback` ya está importado.
- Si todavía no existe, abre el selector de documentos para elegir un `.ipa`.
- Extrae las entradas que pertenecen a `Payload/Payback.app/` al directorio privado de la aplicación.
- Crea el motor mediante `nativeCreate()` y ejecuta el bucle del juego en un hilo dedicado.
- Convierte el framebuffer nativo a un `Bitmap` y lo dibuja sobre la superficie Android.
- Convierte los eventos táctiles y del acelerómetro en llamadas JNI.
- Obtiene audio del motor y lo envía a `AudioTrack`.

El importador conserva únicamente los elementos cuyo nombre comienza por `Payload/Payback.app/`. También comprueba la ruta canónica de destino antes de escribir cada archivo. Para iniciar el juego, el paquete seleccionado debe contener el ejecutable `Payback` dentro de esa carpeta.

## 2. Puente JNI

Archivo:

```text
payback_host/android/app/src/main/cpp/payback_jni.c
```

La actividad carga la biblioteca con:

```java
System.loadLibrary("payback_engine");
```

El puente exporta los métodos nativos usados por `MainActivity`:

| Método Java | Función del motor |
|---|---|
| `nativeCreate` | Crea una instancia `Engine` y configura el juego |
| `nativeRunFrame` | Ejecuta el juego hasta completar un fotograma |
| `nativeBlit` | Copia el framebuffer convertido a un búfer directo |
| `nativeTouch` | Entrega un evento táctil |
| `nativeAccel` | Entrega los valores del acelerómetro |
| `nativeAudio` | Renderiza muestras de audio PCM de 16 bits |
| `nativeAudioRate` | Consulta la frecuencia de muestreo del audio |
| `nativeDestroy` | Libera la instancia del motor |

La instancia `Engine` se devuelve a Java como un `long`; la actividad lo conserva como identificador para las llamadas posteriores.

## 3. Motor nativo

Archivos centrales:

```text
payback_host/engine.c
payback_host/engine.h
payback_host/armcore.c
payback_host/armcore.h
payback_host/hle.c
payback_host/hle.h
payback_host/imports.inc
```

### Carga del ejecutable

`engine_create()` reserva un espacio de direcciones virtual de 1 GiB y carga los segmentos del ejecutable Mach-O de 32 bits ubicado en `Payback.app/Payback`. La reserva usa `mmap` con confirmación bajo demanda; no equivale a reservar 1 GiB de memoria física de inmediato.

El código del juego se ejecuta mediante el intérprete ARMv6 implementado en C (`armcore.c`). El motor inicia la rutina principal del programa y avanza hasta el punto que indica que el fotograma terminó.

### Capa HLE

`imports.inc` contiene 69 entradas de importaciones. `hle.c` implementa las funciones anfitrionas necesarias para que el ejecutable pueda trabajar con archivos, memoria, reloj y otras interfaces del sistema. Los ganchos del motor conectan las direcciones de importación con sus implementaciones.

### Rutinas traducidas

El directorio `payback_host/lifted/` contiene código C generado para tres rutinas del ejecutable:

- `hdr_to16bit`
- `hdr_strongblur`
- `tmap_full_noclip`

Cuando la opción `use_lifted` está activa, el motor intercepta las direcciones correspondientes y ejecuta estas funciones C en lugar de interpretar sus instrucciones ARM una por una.

## 4. Configuración usada por Android

`payback_jni.c` crea `EngineConfig` con estos valores:

| Campo | Valor enviado |
|---|---|
| `use_lifted` | El valor de `lifted`; `MainActivity` lo envía como `true` |
| `skip_media` | `1` |
| `trace_path` | `NULL` |
| `enable_audio` | `1` |

La opción `skip_media` activa los ganchos que omiten las rutas identificadas en el código como `AMV_Stream_Open` y `AMA_Open`. La inicialización del audio del motor se realiza mediante `Apple_InitAudio` y el callback de renderizado.

## 5. Imagen y ritmo de ejecución

El motor mantiene un framebuffer de **480 × 320 píxeles** en formato RGB555. `engine_blit_rgba()` convierte esos píxeles a RGBA8888 para que Android los copie a un `Bitmap` y los dibuje en `SurfaceView`.

La API define `ENGINE_FPS` como 30. `MainActivity` establece un período objetivo de 1/30 de segundo por iteración del bucle. La imagen se escala para caber en la superficie y se centra, conservando la relación de aspecto.

## 6. Entrada táctil y sensores

### Táctil

Los eventos de `MotionEvent` se guardan en una cola concurrente y se aplican en el hilo del juego. Las coordenadas de la pantalla se convierten al espacio lógico de 480 × 320. El motor admite cinco slots táctiles, numerados de 0 a 4.

### Acelerómetro

La actividad registra `Sensor.TYPE_ACCELEROMETER` con `SENSOR_DELAY_GAME`. En `onSensorChanged()` divide los valores por 9.80665 y cambia su signo antes de enviarlos al motor. El manifiesto declara el acelerómetro como una característica opcional.

## 7. Audio

El motor registra un callback nativo y expone la frecuencia de muestreo. La actividad construye un `AudioTrack` estéreo PCM de 16 bits, solicita bloques de 1470 frames al motor y escribe las muestras en modo `WRITE_NON_BLOCKING`.

La frecuencia configurada comienza en 44100 Hz y se sustituye por la frecuencia indicada por el motor cuando esta está disponible.

## 8. Persistencia

La aplicación usa su directorio privado:

```text
files/
├── Payback.app/    # contenido extraído del IPA
└── docs/           # archivos de escritura del juego
```

No se necesita una ruta pública fija para que el motor acceda a estos archivos: `getFilesDir()` proporciona el directorio de la aplicación y esas rutas se pasan a `nativeCreate()`.
