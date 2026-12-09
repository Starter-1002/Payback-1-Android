# Payback Android Port

**Estado del proyecto: estable**

Payback Android Port es una implementación anfitriona para Android que ejecuta el binario ARMv6 de Payback mediante un motor nativo escrito en C. La aplicación Android proporciona la actividad, la superficie de dibujo, la entrada táctil, la lectura del acelerómetro y la salida de audio. El motor interpreta el ejecutable Mach-O y emula las interfaces del sistema que necesita el juego.

El proyecto incluye la aplicación Android, el motor nativo, rutinas traducidas a C, herramientas de análisis y pruebas, capturas y datos auxiliares.

## Características

- Aplicación Android con orientación horizontal y presentación a pantalla completa.
- Motor nativo C99 integrado como `libpayback_engine.so`.
- Puente JNI entre `MainActivity` y la API del motor.
- Intérprete ARMv6 en modo ARM para ejecutar el binario Mach-O de 32 bits.
- Capa HLE para resolver las importaciones del sistema utilizadas por el ejecutable.
- Tres rutinas de alto coste traducidas a C: `hdr_to16bit`, `hdr_strongblur` y `tmap_full_noclip`.
- Framebuffer interno de 480 × 320 píxeles, convertido de RGB555 a RGBA8888 para Android.
- Entrada multitáctil de hasta cinco posiciones y entrada del acelerómetro.
- Renderizado de audio nativo conectado a `AudioTrack`.
- Herramientas para emulación de referencia, captura de fotogramas, desensamblado, perfilado y validación diferencial.

## Captura del proyecto

![Partida ejecutándose en Android](captura_motor_nativo_partida.png)

![Pantalla de calibración](captura_menu_calibracion.png)

## Inicio rápido

### Abrir y compilar la aplicación

1. Abrí Android Studio.
2. Seleccioná **Open** y elegí la carpeta `payback_host/android`.
3. Esperá a que termine la sincronización de Gradle.
4. Comprobá que estén instalados Android SDK Platform 34, Android NDK y CMake desde el SDK Manager. El proyecto declara CMake mínimo 3.18.
5. Seleccioná el módulo `app` y ejecutá **Build > Build Bundle(s) / APK(s) > Build APK(s)**.

La salida de depuración se genera en:

```text
payback_host/android/app/build/outputs/apk/debug/app-debug.apk
```

Los pasos completos están en [docs/COMPILACION_ANDROID.md](docs/COMPILACION_ANDROID.md).

### Primera ejecución

La aplicación necesita importar el paquete de archivos del juego. Al iniciarse por primera vez, abre el selector de documentos y solicita un archivo `.ipa`.

El importador espera que el archivo contenga esta estructura interna:

```text
Payload/Payback.app/Payback
Payload/Payback.app/Data/...
```

Seleccioná el `.ipa` correspondiente. La aplicación extrae las entradas que están dentro de `Payload/Payback.app/` a su almacenamiento privado y después inicia el motor. La ubicación utilizada por la aplicación es `files/Payback.app/`; los datos de escritura del juego se guardan en `files/docs/`.

El APK generado contiene el anfitrión Android y la biblioteca nativa; la importación del `.ipa` aporta los archivos que el motor carga durante la ejecución.

## Configuración del módulo Android

Los valores siguientes corresponden a los archivos incluidos en esta versión del repositorio.

| Propiedad | Valor |
|---|---|
| Proyecto Gradle | `PaybackPort` |
| Android Gradle Plugin | `8.13.2` |
| Gradle Wrapper | `8.14.8` |
| Namespace | `com.example.payback` |
| Application ID | `com.example.payback` |
| Compile SDK | `34` |
| Target SDK | `34` |
| Minimum SDK | `24` |
| Version code | `1` |
| Version name | `0.1` |
| ABI configuradas | `arm64-v8a`, `x86_64` |
| CMake mínimo | `3.18` |
| Biblioteca JNI | `payback_engine` |

El proyecto no fija una revisión concreta de NDK mediante `ndkVersion`; Android Studio puede usar la revisión instalada y configurada en el SDK.

El estado funcional del proyecto se documenta como estable. El `versionName` y el `versionCode` internos se muestran tal como están definidos en `app/build.gradle`; no representan por sí mismos una etiqueta semántica de Git.

## Estructura del repositorio

```text
Payback_proyecto/
├── README.md
├── CHANGELOG.md
├── CONTRIBUTING.md
├── .gitignore
├── docs/
│   ├── ARQUITECTURA.md
│   ├── COMPILACION_ANDROID.md
│   └── PRUEBAS_Y_HERRAMIENTAS.md
├── payback_host/
│   ├── README.md
│   ├── android/
│   │   ├── app/src/main/java/       # Actividad Android y ciclo de vida
│   │   ├── app/src/main/cpp/        # Puente JNI y CMake Android
│   │   ├── build.gradle
│   │   ├── settings.gradle
│   │   └── gradle/wrapper/          # Gradle Wrapper
│   ├── armcore.c / armcore.h        # Intérprete ARM
│   ├── engine.c / engine.h          # API y ciclo de ejecución
│   ├── hle.c / hle.h                # Interfaces de sistema simuladas
│   ├── imports.inc                  # Tabla de importaciones
│   ├── lifted/                      # Rutinas traducidas a C
│   └── tests/                       # Pruebas del motor y JNI
├── payback_tools/
│   ├── README.md
│   ├── requirements.txt
│   └── ...                          # Herramientas de análisis y validación
├── frames/                          # Capturas y datos de fotogramas
├── captura_*.png                    # Capturas de la aplicación
├── mapa_*.png                       # Mapas renderizados
└── ama2wav.c                        # Decodificador AMA a WAV
```

## Documentación

- [Arquitectura del motor y comunicación Android/JNI](docs/ARQUITECTURA.md)
- [Compilación Android Studio](docs/COMPILACION_ANDROID.md)
- [Pruebas y herramientas de desarrollo](docs/PRUEBAS_Y_HERRAMIENTAS.md)
- [Motor anfitrión y API C](payback_host/README.md)
- [Herramientas Python y utilidades](payback_tools/README.md)
- [Guía de contribución](CONTRIBUTING.md)
- [Registro de cambios](CHANGELOG.md)

## Artefactos de compilación

Los directorios `build/`, `.gradle/` y `.cxx/`, las configuraciones locales y los APK generados se excluyen del repositorio mediante `.gitignore`. Las compilaciones se regeneran desde Android Studio. El APK adjunto por separado a esta entrega procede de la variante `debug` que estaba dentro del ZIP original.
