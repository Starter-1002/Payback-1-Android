# Compilación Android

## Proyecto que se debe abrir

Abrí en Android Studio esta carpeta, no la carpeta superior del repositorio:

```text
payback_host/android
```

El proyecto contiene un módulo de aplicación llamado `app`.

## Herramientas y versiones declaradas

| Componente | Configuración del proyecto |
|---|---|
| Android Gradle Plugin | `8.13.2` |
| Gradle Wrapper | `8.14.8` |
| Android SDK Platform | `34` |
| `minSdk` | `24` |
| `targetSdk` | `34` |
| CMake mínimo | `3.18` |
| C estándar | `C99` |
| ABI | `arm64-v8a`, `x86_64` |

El módulo no define `ndkVersion` en `app/build.gradle`. Instalá el NDK y CMake desde **Tools > SDK Manager > SDK Tools** y dejá seleccionada una instalación compatible con el proyecto. Para el plugin Android incluido, utilizá un JDK 17 o posterior; podés seleccionar el JDK integrado de Android Studio en la configuración de Gradle.

## Compilar desde Android Studio

1. Abrí Android Studio y seleccioná **Open**.
2. Elegí `payback_host/android`.
3. Esperá a que termine **Gradle Sync**.
4. Si el IDE solicita componentes del SDK, instalá Android SDK Platform 34, NDK y CMake.
5. Seleccioná la configuración `app`.
6. Conectá un dispositivo o iniciá un emulador compatible con alguno de los ABI declarados.
7. Ejecutá **Build > Build Bundle(s) / APK(s) > Build APK(s)**.

El APK de depuración queda en:

```text
payback_host/android/app/build/outputs/apk/debug/app-debug.apk
```

## Compilar desde terminal

Desde `payback_host/android`:

En macOS o Linux:

```bash
./gradlew :app:assembleDebug
```

En Windows:

```bat
gradlew.bat :app:assembleDebug
```

El comando usa la versión de Gradle indicada por `gradle/wrapper/gradle-wrapper.properties`.

## Generar una variante firmada

Para producir una APK de lanzamiento desde Android Studio:

1. Abrí **Build > Generate Signed Bundle / APK**.
2. Seleccioná **APK**.
3. Creá o seleccioná el almacén de claves de firma.
4. Elegí la variante `release` y completá el asistente.
5. Conservá el archivo de claves y sus contraseñas fuera del repositorio.

La configuración de firma no está guardada en los archivos del proyecto.

## Importación inicial del paquete del juego

Compilar el APK no copia el paquete del juego dentro de la aplicación. En el primer inicio, `MainActivity` solicita un archivo `.ipa` cuando todavía no existe `files/Payback.app/Payback`.

El importador busca entradas bajo:

```text
Payload/Payback.app/
```

y espera encontrar el ejecutable:

```text
Payload/Payback.app/Payback
```

Seleccioná el `.ipa` en el selector de documentos de Android. La aplicación realiza la extracción en un hilo separado y, cuando termina, inicia el motor.

## Configuración de la aplicación

Archivo: `app/build.gradle`.

```groovy
namespace 'com.example.payback'
compileSdk 34

applicationId 'com.example.payback'
minSdk 24
targetSdk 34
versionCode 1
versionName '0.1'

ndk {
    abiFilters 'arm64-v8a', 'x86_64'
}
```

La versión interna indicada por el módulo es `0.1` (`versionCode 1`). El estado del proyecto se documenta como estable; para publicar una nueva versión de la aplicación, actualizá estos valores junto con el registro de cambios.

## Archivos locales y salidas generadas

`local.properties` contiene la ruta del SDK en cada equipo y no se distribuye. Tampoco se deben versionar los directorios generados por Gradle, CMake o Android Studio. El `.gitignore` del repositorio ya excluye esas rutas.

Para reconstruir desde cero, Android Studio volverá a generar `build/`, `.gradle/` y `.cxx/` durante la sincronización y compilación.

## Problemas habituales

### No se encuentra `libpayback_engine.so`

Comprobá que la compilación nativa terminó correctamente y que el dispositivo utiliza uno de los ABI declarados en `app/build.gradle`.

### La aplicación muestra el selector de archivos al iniciar

Es el flujo esperado cuando todavía no existe `files/Payback.app/Payback`. Seleccioná el paquete `.ipa` que contenga la estructura indicada arriba.

### El motor no inicia después de importar

Verificá que el `.ipa` contenga `Payload/Payback.app/Payback` y los datos del juego bajo `Payload/Payback.app/`. Revisá el mensaje de Android y el registro de ejecución para obtener el error concreto.

### Gradle no encuentra el SDK

Configurá el SDK desde **Tools > SDK Manager**. No copies `local.properties` de otra máquina: la ruta `sdk.dir` depende de cada instalación.
