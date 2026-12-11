# payback_host - motor nativo para Payback (iOS 2.1)

Ejecuta el binario ARMv6 **original** de Payback con los datos de **tu propio IPA**, sin emulador externo: un intérprete de ARM en C
(`armcore.c`), una simulación de las 69 importaciones del sistema (`hle.c`) y, opcionalmente, las rutinas ensamblador más pesadas
traducidas automáticamente a C (`lifted/`, generadas con `../payback_tools/arm2c.py`).
No incluye nada del juego: necesita `Payload/Payback.app` extraído de tu IPA.

## Compilar y probar (Linux/macOS)
    make
    ./payback_host /ruta/Payback.app --docs /tmp/docs --frames 400 --skip-media --lift \
        --taps '100,6,240,212;170,6,240,230;240,6,240,102;275,6,240,120;310,6,240,220' --save 400 --out /tmp/out
Los fotogramas se guardan en bruto (480x320, RGB555 little-endian). Otras opciones: `--audio --wav f.wav`, `--accel x,y,z@fotograma`,
`--measure a,b` (ms por fotograma), `--trace f` (llamadas al sistema).

## API (engine.h)
`engine_create` / `engine_run_frame` (un fotograma a ~30 Hz) / `engine_framebuffer` / `engine_blit_rgba` / `engine_touch` /
`engine_set_accel` / `engine_audio_render` / `engine_destroy`. Un solo hilo: el anfitrión llama a `engine_run_frame` y, entre llamadas,
inyecta entrada y pide audio.

## Pruebas
- `tests/run_parity.sh`: compara el motor con la referencia de Unicorn (mismas llamadas al sistema y mismos fotogramas).
- `tests/jnitest/`: prueba el puente JNI desde Java en PC.

## Android (esqueleto, SIN COMPILAR NI PROBAR en un dispositivo)
`android/` contiene el proyecto Gradle + NDK (arm64-v8a y x86_64), el puente JNI (compilado y probado en PC con jni.h real)
y `MainActivity.java` (importa el IPA, hilo del juego a 30 Hz, toques con cola, acelerómetro, AudioTrack).
Pasos: abrir `android/` en Android Studio, ajustar la versión del plugin de Gradle, compilar, instalar, elegir tu `.ipa` al arrancar.

## Limitaciones conocidas
- Vídeo de intro y música de streaming desactivados (`skip_media`): sus hilos no se ejecutan todavía.
- Multitoque no verificado (solo se ha comprobado un dedo). El mapeo del acelerómetro de Android a iOS es una hipótesis.
- Fotogramas con tráfico/combate sin medir. Rendimiento en móvil sin medir.
- Solo se ha ejecutado en x86-64 Linux. iOS: el intérprete no necesita JIT, pero no se ha probado el proyecto de Xcode (no existe aún).
