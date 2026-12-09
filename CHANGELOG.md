# Registro de cambios

Este registro comienza con la base estable incluida en el ZIP de proyecto utilizado para preparar el repositorio.

## Base estable documentada

- Aplicación anfitriona Android con actividad `MainActivity` y presentación horizontal.
- Importación del paquete `Payback.app` desde un archivo `.ipa` mediante el selector de documentos.
- Biblioteca nativa `libpayback_engine.so` conectada mediante JNI.
- Intérprete ARMv6 en modo ARM y capa HLE con 69 importaciones.
- Rutinas traducidas a C para `hdr_to16bit`, `hdr_strongblur` y `tmap_full_noclip`.
- Framebuffer de 480 × 320 en RGB555, con conversión a RGBA8888 para Android.
- Entrada multitáctil y lectura del acelerómetro.
- Renderizado de audio nativo conectado con `AudioTrack`.
- Herramientas de emulación de referencia, captura, perfilado y comparación de resultados.
- Proyecto Android configurado con Android Gradle Plugin 8.13.2, Gradle 8.14.8 y SDK 34.

## Metadatos de la aplicación en esta base

El módulo `app` declara `versionCode 1` y `versionName '0.1'`. Estos valores describen el paquete Android incluido en esta base de código.
