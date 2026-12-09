# Herramientas de Payback

Este directorio reúne scripts de inspección, emulación de referencia, generación de rutinas C, renderizado y perfilado.

## Instalación

```bash
python3 -m pip install -r requirements.txt
```

Dependencias incluidas en `requirements.txt`:

- Unicorn
- Capstone
- NumPy
- Pillow

Definí `PAYBACK_ROOT` para indicar la carpeta `Payback.app` que contiene `Payback` y `Data/`:

```bash
export PAYBACK_ROOT="/ruta/a/Payload/Payback.app"
```

## Scripts

### Emulación y ejecución de referencia

- `emu.py`: configura Unicorn para ejecutar el Mach-O ARM e implementar servicios anfitriones.
- `ref_run.py`: ejecuta una cantidad de fotogramas, aplica entradas y registra llamadas.
- `boot_game.py`: arranca el bucle principal y captura fotogramas.
- `run_loadmap.py`: ejecuta la rutina de carga de mapas.
- `play_input.py`: inyecta eventos táctiles en fotogramas seleccionados.

### Desensamblado y traducción

- `armdis.py`: desensamblado ARM con anotaciones de símbolos e importaciones.
- `arm2c.py`: traducción de rutinas ARM seleccionadas a C.
- `lifted/`: código generado y runtime C utilizado por las rutinas traducidas.

### Validación y perfilado

- `validate_lift.py`: compara la ejecución de rutinas traducidas con la referencia.
- `profile_frames.py`, `slice_profile.py` y `slice_profile_game.py`: perfilado por función o segmento.
- `measure_frames.py`, `timing_test.py`, `bench.py` y `ubench_unicorn.py`: mediciones de ejecución.
- `where_stuck.py`: inspección de la posición de ejecución.

### Renderizado

- `render_map.py`: genera imágenes de mapas a partir de los datos extraídos.
- `render_frame.py`: utilidad auxiliar de renderizado de fotogramas.

## Archivos auxiliares

- `ii.txt`: entradas de importación y sus direcciones.
- `syms.txt`: símbolos y direcciones del ejecutable.
- `play_300.png`, `play_380.png`, `play_465.png`: capturas auxiliares de ejecución.

## Convenciones de ejecución

Ejecutá los scripts desde este directorio cuando utilicen rutas relativas a `ii.txt`, `syms.txt` o `lifted/`.

Los resultados temporales, perfiles y fotogramas nuevos deben guardarse en una carpeta de salida separada. No sobrescribas los archivos de referencia usados por las pruebas diferenciales.

La prueba de integración que compara el motor nativo con la referencia está en `../payback_host/tests/run_parity.sh`; su uso se documenta en [../docs/PRUEBAS_Y_HERRAMIENTAS.md](../docs/PRUEBAS_Y_HERRAMIENTAS.md).
