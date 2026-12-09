# Guía de contribución

## Alcance

Las contribuciones pueden abarcar la aplicación Android, el motor C, la capa HLE, las rutinas traducidas, las herramientas Python, las pruebas y la documentación.

## Antes de modificar el motor

1. Identificá qué capa es responsable del comportamiento: Android, JNI, API del motor, intérprete, HLE o rutina traducida.
2. Mantené sincronizados los nombres y firmas de los métodos nativos declarados en `MainActivity.java` y exportados en `payback_jni.c`.
3. Conservá la API pública de `engine.h` o documentá expresamente cualquier cambio.
4. Al modificar una rutina de `lifted/`, ejecutá su validación diferencial cuando corresponda.

## Convenciones

- El código del motor utiliza C99.
- Mantené las funciones pequeñas y las responsabilidades separadas.
- Usá nombres descriptivos y comentarios para explicar decisiones de bajo nivel.
- Evitá introducir dependencias nuevas si una función existente resuelve la necesidad.
- No agregues rutas absolutas del equipo de desarrollo.
- Actualizá la documentación cuando cambien la configuración de Gradle, la API JNI, las entradas, los sensores o el formato de datos.

## Comprobaciones antes de enviar cambios

- Sincronizá y compilá el módulo Android desde Android Studio.
- Ejecutá `payback_host/tests/run_parity.sh` cuando el cambio afecte la lógica del motor o las rutinas traducidas.
- Para cambios de interfaz o entrada, probá la actividad en un dispositivo y anotá el modelo, la versión de Android y el ABI.
- Para cambios de audio, describí la frecuencia de muestreo y la configuración usada durante la prueba.
- Revisá `git diff` y comprobá que no se incluyan cachés, APK temporales, archivos `local.properties` ni configuraciones personales del IDE.

## Pull requests

Cada solicitud debería incluir:

- Resumen del cambio y motivo.
- Archivos o módulos afectados.
- Pasos de prueba y resultado.
- Capturas o registros cuando el cambio sea visual o afecte al comportamiento en ejecución.
- Cambios de documentación asociados.
