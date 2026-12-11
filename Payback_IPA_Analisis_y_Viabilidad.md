# Payback 1.10 (iOS 2.1) — Análisis del IPA y viabilidad de port

> Archivo analizado: `Payback_1_10_ios_2_1.ipa` (229.929.276 bytes, ZIP sin comprimir "store", 612 entradas, 257,3 MB descomprimido)
> Convención: **[V]** = verificado directamente en el IPA · **[I]** = inferido (símbolos/cabeceras), hay que confirmarlo con desensamblado · **[E]** = estimación mía

---

## 1. Resumen ejecutivo

- **Payback** es un clon estilo GTA 1/2 (vista cenital, mundo de cubos) de **Apex Designs**. Esta build es la v1.10 para iPhone OS 2.1, año 2009. [V]
- El binario es **Mach-O ARMv6 de 32 bits, NO cifrado (FairPlay `cryptid = 0`) y con 5.485 símbolos sin strippear** [V]. Eso es una ventaja enorme: se puede abrir en Ghidra/IDA con nombres de función reales (`MainLoop`, `DrawCubeSidesComplex1`, `ProcessTrigger_00_3`, `AMA_Decode`…).
- El juego es **un motor C propio con renderizador por software y mucho ensamblador ARM a mano**, heredado de un port previo para GBA/GP2X (símbolos `gp2x_*`, `HW_*`, `LINK_*`, `MMU_Hack`, `CPU_SetClock`, `iwram`). [I]
- La capa específica de iOS es **minúscula**: 3 clases Objective-C (`PaybackAppDelegate`, `Display`, `ImageProducer32bit`), un `CGBitmapContext` para volcar el framebuffer, `AudioUnit` para sonido, acelerómetro y toques. [V]
- Todo el contenido (mapas, texturas, geometría, audio, vídeo) está en `Data/` en **formatos propios**, ninguno estándar. [V]

**Calibración rápida** (detalle en §9–§10):

| Destino | Mejor ruta | Probabilidad de acabar jugable [E] | Esfuerzo [E] |
|---|---|---|---|
| Android | Emular el binario ARMv6 original con shims (HLE) | **~90 %** (ya hecho como motor nativo en C: juega, con audio, idéntico a la referencia; falta compilar y probar en un móvil, ver Anexo H) | 1–2 meses |
| Android | Decompilar a C y recompilar (reescribiendo el ASM) | ~65 % | 4–8 meses |
| Android | Reimplementar desde cero (p. ej. Godot) | ~40 % | 8+ meses |
| Android e iOS | **Recompilación estática automática** (traductor ARM→C `arm2c.py`, Anexo G) | ~65–70 % | 3–6 meses |
| iOS moderno | Decompilar a C y recompilar para arm64 | ~65 % | (compartido con Android) |
| iOS moderno | Emular el binario original | ~45–50 % | 1–2 meses + límites de JIT |
| iOS moderno | Ejecutar el IPA tal cual | **0 %** (32 bits no corre en iOS ≥ 11) | — |

**Conclusión:** sí es portable. La ruta con mejor relación esfuerzo/resultado para *tener algo jugando pronto* es **emulación del binario + shims**; la ruta que da un port "de verdad" para Android **e** iOS moderno con un único código es **decompilar a C** (los símbolos lo hacen realista).

---

## 2. Identificación de la app [V]

| Campo | Valor |
|---|---|
| Nombre | Payback |
| Bundle ID | `JUYB4U94BC.net.apex-designs.payback` |
| Versión (`CFBundleVersion`) | 1.10 |
| SDK / `MinimumOSVersion` | iphoneos 2.1 / 2.1 |
| Orientación | Landscape Left forzado |
| Barra de estado | Oculta |
| Icono | `small_57x57.png` (prerendered) + `iTunesArtwork` 512×512 JPEG |
| Splash | `Default.png` 320×480 (PNG formato CgBI de Apple) |
| Idiomas declarados | en, fr, de, it, es, pl |
| `get-task-allow` | false (build de distribución) |
| `SignerIdentity` | presente (`Apple iPhone OS Application Signing`) |
| Copyright en binario | © 2009 Apex Designs · www.apex-designs.net |
| FAQ (URL en binario) | `http://www.apex-designs.net/payback_faq_iphone.html` (probablemente muerta) |

---

## 3. Estructura del IPA

```
Payload/Payback.app/
├── Payback                  3,39 MB  Mach-O ARMv6
├── Info.plist · Entitlements.plist · PkgInfo · MainWindow.nib
├── Default.png · small_57x57.png
└── Data/
    ├── Additional/   7 ficheros    5,85 MB   (mundo: cubos, texturas, caras, rutas, puntos, sonido)
    ├── Backgrounds/  2 ficheros    0,92 MB   (day.raw / night.raw, 460.800 B c/u, RGB crudo; ver §6)
    ├── Instructions/ 21 ficheros   0,37 MB   (a/b/c.raw + textos 6 idiomas × 3)
    ├── Maps/         33 ficheros  26,2 MB    (11 niveles × .csr/.lmd/.lmr)
    ├── Music/        20 ficheros 175,95 MB   (19 pistas .ama + _Playlist.txt)
    ├── Speech/      507 ficheros  30,44 MB   (voces .wav.ama)
    ├── Video/        2 ficheros   13,82 MB   (Intro.amv + Intro.ama)
    └── circle_56x56x8bit.raw · wheel_24x408x8bit.raw   (gráficos de UI)
```

**Dónde está el peso:** 69 % es música (176 MB). Para un port a Android eso condiciona el tamaño del APK (>150 MB → usar Play Asset Delivery/OBB, o recodificar a OGG/Opus).

---

## 4. El ejecutable

### 4.1 Cabecera Mach-O [V]

- CPU: ARM (**armv6**), `MH_EXECUTE`, sin cifrado (`cryptid` 0).
- Modo de código: **100 % ARM, 0 símbolos marcados Thumb** [V]; ~78 % de las palabras de `__text` con condición `AL`, coherente con ARM puro.
- Instrucciones VFP-like detectadas: ~445 palabras (posible uso puntual de coma flotante; `powf`/`asinf` se importan de libm). [I]

| Segmento / sección | Tamaño | Notas |
|---|---|---|
| `__TEXT.__text` | 1.403.588 B | Código (~351 k palabras incl. literal pools) |
| `__TEXT.__const` | 1.781.612 B | Datos embebidos: fuentes (`FontOption/Text/Title/Button`), iconos, tablas |
| `__TEXT.__cstring` | 6.016 B | Mensajes de error, rutas, textos |
| `__DATA.__common` | **26.343.844 B** | ≈26 MB de BSS: buffers de pantalla, cachés de textura/lightmap, mapas… |
| `__DATA.__data` | 23.956 B | |
| Permisos `__TEXT` / `__DATA` | r-x / rw- | |

### 4.2 Librerías enlazadas [V]

Foundation, UIKit, **OpenGLES (enlazado pero sin ninguna llamada importada)**, QuartzCore, AudioToolbox, CoreGraphics, CoreFoundation, libSystem, libobjc, libgcc.

**Todo el renderizado es por software**; OpenGLES está enlazado sin usarse.

### 4.3 Superficie de plataforma realmente usada [V]

Es lo único que habría que reemplazar para un port de capa:

| Área | API importada |
|---|---|
| App / ventana | `UIApplicationMain`, `UIView`, `UIApplication` (idle timer, `openURL`), `NSBundle.resourcePath`, `NSUserDefaults` (idioma `AppleLanguages`) |
| Vídeo | `CGBitmapContextCreate` → `CGBitmapContextCreateImage` → `drawRect:` (volcado del framebuffer); `CATransform3DMakeRotation` (rotar a landscape) |
| Entrada | `UIAccelerometer` (volante por inclinación), `touchesBegan/Moved/Ended/Cancelled` (multitoque) |
| Audio | `AudioSession*` + `AudioComponent/AudioUnit` (callback `_playbackCallback`) |
| Ficheros | `fopen/fread/fwrite/stat/statvfs/opendir/readdir/rename/remove/sync`, `NSSearchPathForDirectoriesInDomains` (Documents) |
| Hilos | `pthread_create/join` (streaming de música y vídeo), `usleep`, `sched_yield` |
| Libc/math | `malloc/realloc/free/mem*/str*/printf/rand/time/gettimeofday`, `powf`, `asinf`, `__divsi3/__modsi3/__udivdi3` |

Son ~150 símbolos de sistema; el resto de los 880 importados son variables/clases propias.

---

## 5. Arquitectura del motor (deducida de símbolos) [I]

### 5.1 Linaje
Símbolos `gp2x_sound_*`, `gp2x_backlight_on`, `CPU_SetClock`, `MMU_Hack`, `temp_addr_iwram`, `HW_screen15`, `LINK_SendAndReceive`, `MP_*`, `multiplayer_*` → el motor viene de una versión de consola portátil (GP2X/GBA-like) con multijugador por cable. En iOS esas funciones existen pero el multijugador está inerte (no hay sockets/GameKit importados). Los nombres de mapas multijugador (`The Killing Zone`, `Little Chicago`, `Woods`, `Desert Deathmatch`, `Tank Warfare`, `The Big Track`, `Real Park`, `Isla Nublar`) están en `cstring`.

### 5.2 Renderizado
- **Framebuffer "chunky"** propio (`ChunkyScreen`, `NewChunkyScreen`, `true_fb`), 16 bpp interno con tablas de paleta/LUT (`ColourLUT`, `palette_*`, `AlphaTable`), que se rota a 480×320 (`Rotate480x320`, `Rotate480x320_alt`) y se vuelca por `CGBitmapContext`.
- **Mundo de cubos** ("cube stacks"): `DrawCubeTopsSimple1..4`, `DrawCubeSidesSimple1..4`, `DrawCubeSidesComplex1..4`, `drawCubeTop/Side1..4`. Cuatro variantes por orientación de cámara.
- **Rasterizador de triángulos** con muchas variantes: `Tmap`, `TmapFullNoClip/Clip`, `Tmap16Bit(256)`, `Genlock` (transparencia por color clave), `Plain`, `Flat*`, `Reflect` (envmap), `Add/Sub/Average` (blending), `GroundAlpha*` (sombras/efectos en suelo).
- **Iluminación "HDR"** (`HDR_*`, `ToneMap*`, `HDR_StrongBlur*`, `HDR_To16Bit_Blur*`, `HDR_ApplyLightmap`): lightmaps precalculados (`.lmd/.lmr`) con IDCT propia (`HDR_DecodeDCT`, `IDCT`), tone-mapping y blur por software. Muy probablemente un coste de CPU alto.
- **Objetos**: vehículos/personas/armas/scenery con puntos 3D (`ObjDoPointSetup_asm`, `ObjDraw_asm`, `od_*`), sombreado (`ObjDoLighting`), envmapping.
- **Efectos**: partículas, destellos (`AddFlare`), explosiones, sangre, humo, fuego, shockwave.
- **Fuentes**: tres fuentes embebidas, texto alfa por software (`FONT_DrawChar_Alpha16`, `...AnyAlpha`).

### 5.3 Ensamblador ARM y "plantillas de instrucciones" (CORREGIDO tras el desensamblado en Termux)
Hay cientos de etiquetas de ASM a mano dentro de `__text` (`Tmap_end_loop`, `SFX_MixBatch_loop_fast8`, `AMV_DecodeDCT_loop`, `od_*`, `cgh_*`…) y un bloque de símbolos llamados `_quick_instruction`, `_slow_instruction`, `_stored_instruction`, `_instruction_mask`, `_DrawAlphaCode1_32`, `_dcss_*_instruction_add/sub`… En la primera versión de este informe lo interpreté como **código automodificable**. Con el desensamblado y los símbolos reales (`llvm-nm -m`, capstone) **esa hipótesis queda sin respaldo**:

- Esos símbolos están en `(__TEXT,__text)`, direcciones `0x8016c–0x80310` y `0x8105c–0x810a4`. `__TEXT` es r-x, no escribible. [V]
- El bloque `0x8016c–0x80310` tiene 105 palabras, de las que **solo 31 son distintas de cero**. Son plantillas ARM constantes (p. ej. `0xe1a04003` = `mov r4,r3`, `0xe12fff12` = `bx r2`) y máscaras (`0x00ff00ff`, `0xfffff000`); el resto son placeholders a cero. [V]
- **0 escrituras** PC-relativas a ese bloque, **0 referencias** `adr`-style y ninguna palabra de literal pool dentro de `__text` que apunte a él. [V]
- **No hay ninguna instrucción `mcr`/`mrc`/`svc`** reales en el código (no hay limpieza de caché de instrucciones) y no se importa `sys_icache_invalidate`/`mprotect`. [V]
- Las variables calientes del rasterizador (`_sx0`, `_left_delta_x`, estado de `DAT_ReadBits`…) viven en una estructura **`_AsmVars` en BSS** (`ldr ip, =_AsmVars+108`), no en ese bloque. [V en `DAT_ReadBits`]
- Los saltos indirectos (430) son mayoritariamente tablas de `switch` (`ldr pc, [pc, rN, lsl #2]`, p. ej. en `ProcessTrigger_*`, `MENU_ProcessMenu`) y saltos calculados dentro de rutinas ASM (`MotionChunkCopy`, `GroundAlpha*`). [V]

**Lectura más probable [I]:** el bloque es un **resto del generador de código del port GP2X/GBA** (donde sí se parcheaban bucles internos) que la build de iOS ya no usa. Queda por confirmar que ninguna ruta de ejecución genera código, pero el riesgo que expuse antes era mayor de lo que indican los datos.

Consecuencias:
- (a) Las rutinas ASM (`Tmap*`, `Genlock*`, `HDR_*`, `AMV_*`, `AMA_*`, `SFX_MixBatch`) siguen teniendo que **reescribirse en C** para una ruta nativa, pero son bucles con parámetros en `_AsmVars`, que es un patrón bastante más fácil de portar que código autogenerado.
- (b) `DrawAffineTriangle` y similares son **C compilado** (prólogo gcc normal) que prepara parámetros y llama a las rutinas ASM.
- (c) Un emulador de CPU las ejecuta tal cual, sin necesidad de RWX.

### 5.4 Audio
- Mezclador software propio (`SFX_Mix`, `SFX_MixBatch*`, `MUSIC_Render`, `DoAudio`), salida por AudioUnit.
- **Códec propio `.ama`**: cabecera con magia `0x4B8E76D4` (`D4 76 8E 4B`), frecuencia 44.100 Hz en el offset 10, decodificador con LUTs en ASM (`AMA_DecodeMono/Stereo`, `AMA_ReadBits`, `AMA_DecompressVal_lut1..3`). [V cabecera / I formato]
- Música en streaming por hilo (`AMA_Stream_Thread`, caché `music_cache`), con `_Playlist.txt` (19 pistas de artistas licenciados/cedidos: Dispatch, Little Bitchard, Cynic Guru, Anomos, Radix, etc.).
- Voces: `Data/Speech/<ciudad><nivel>-<n>.wav.ama` (prefijos 00, 01, 10, 11, 20, 21 + `hijackN` + 19.xx…). [V nombres]

### 5.5 Vídeo
- `Intro.amv` con cabecera `00 56 4D 41` ("\0VMA") — **variante propia de AMV** (formato de MP3/MP4-players chinos: MJPEG-like con IDCT + YUV→RGB, audio ADPCM). Decodificador propio en ASM (`AMV_DecodeFrame`, `AMV_IDCT`, `MotionChunkCopy`, `ConvChunkYUVToBGR_alt`) con audio separado `Intro.ama`. [V cabecera / I formato]

### 5.6 Lógica de juego y misiones
- **Las misiones están compiladas en C**, no son datos: `InitScript_00/01/10/11/20/21`, `ProcessTrigger_00_0 … 00_19, 01, 10, 11, 20, 21`, `DoRace`, `DoHijack`, `DoKidnap`, `DoBus`, `DoRCBomb`, `DoSeekDestroy`, `BlowUpGarage`, `TriggerAlarm`, `AddGuards`…
- Eso implica: para reproducir las misiones hay que **portar ~40 funciones de script** (decompiladas o reescritas), no solo leer datos.
- Triggers/to-do list, IA de policía y drones (`AddPolice`, `ScareDrones`, `MakeDrone`, `SetAggressiveness`), rutas A* sobre nodos (`Route`, `MapRouteData.dat`), colisiones por cubo (`GetCollideInfo_*`, `LineOfSight`).

### 5.7 Persistencia
- `Payback.ini`, `Slot%d.ini`, `P%dS%d.sav` (slots de partida), `Resume.sav`, `Retry.sav`, `%s.rec` (replays grabados), perfil con estadísticas (`PROFILE_*`). Cheat en cadena: `IDKFA`.
- Los replays son **grabación de inputs + semilla aleatoria** (`RecordMovie`, `RewindMovie_SetSeed`, `random_seed`) → el motor es **determinista**, lo cual es muy útil para validar un port (reproducir un `.rec` y comparar).

### 5.8 Protección / anti-tamper [I]
- Cadena ofuscada `Qbzcbdl` = **"Payback" con cada letra +1** (cifrado César) y símbolos de aspecto ofuscado (`iuzdfgibu`, `cbshvdbh`, `oiijglk`): casi seguro comprobaciones anti-copia/anti-crack. `SignerIdentity` presente en el plist es el chequeo clásico de la época. Es parcheable, pero hay que localizarlo para que el port no se autosabotee (degradación del juego, cierre, etc.).
- Hay textos de **versión demo** en el binario (por ejemplo, la demo de 5 minutos en alemán). La build parece compartir código con la demo.

---

## 6. Formatos de datos

| Fichero | Tamaño | Qué se ve | Estado |
|---|---|---|---|
| `Additional/Cubes.dat` | 1,30 MB | 4 B de longitud + **21.715 registros de 60 bytes** (1.302.900 / 60 exacto) [V] | **Formato descifrado y verificado**: pila de 3 cubos de 20 B (Anexo C). Renderizado cenital correcto de los mapas |
| `Additional/CubeTextureData.dat` | 2,42 MB | Prefijo longitud + datos; 2.416.704 = 590 × 4096 + 64 | **590 texturas de 4096 B** verificado: el índice máximo de textura en los 21.715 cubos es 589 (Anexo C). Los 64 B extra no se han identificado |
| `Additional/FaceData.dat` | 0,49 MB | Prefijo longitud + datos de caras/polígonos | Por descubrir |
| `Additional/ObjTexData.dat` | 0,54 MB | Prefijo longitud + datos; 536.576 = **131 × 4096** exacto | Compatible con 131 texturas de 4096 B [I] |
| `Additional/PointData.dat` | 0,17 MB | Prefijo longitud + vértices 16 bit con signo (aspecto de coordenadas) | Mallas 3D de objetos |
| `Additional/MapRouteData.dat` | 0,16 MB | Nodos de rutas | Grafo de ruteo |
| `Additional/SoundData.dat` | 0,77 MB | Muestras 8 bit con signo (`fd fd fd…`) | SFX PCM 8 bit probables |
| `Maps/N.csr` | 32.768 B (todos) | 128×128 `uint16`; el juego lo lee con un único `fread` de 0x8000 B [V] | **Cada celda = índice (0..21714) a un registro de `Cubes.dat`** (el código hace `índice × 60`) [V]. Los índices máximos crecen por nivel hasta 21.714 en el nivel 10 |
| `Maps/N.lmd` | 0,36–3,67 MB | Se lee entero (`stat` + `fread`) y lo procesa `ReadMapLighting` | Lightmaps/HDR comprimidos; formato interno por descifrar |
| `Maps/N.lmr` | 44–99 KB | Se lee entero y se analiza con **`DAT_Read1Bit`/`DAT_ReadBits`** (lector de bits compartido con el vídeo AMV) en un bucle de 128 entradas de 0xA8 B, con campos de 21 bits [V del código] | Tabla bit-empaquetada de 128 entradas; semántica por descifrar |
| `Backgrounds/day|night.raw` | 460.800 B | Triples RGB (`48 56 C4 …`), sin cabecera [V] | **Imagen cruda RGB 8:8:8** (460.800 = 640×240×3 o 320×480×3) |
| `Instructions/a|b|c.raw` | 115.200 B | Imagen cruda | 115.200 = 320×120×3 (RGB 8:8:8) [E] |
| `Instructions/<idioma>_N.txt` | ~1 KB | Texto plano UTF-8/Latin-1 con `\c`, `\a`, `\b` como escapes de página/imagen | **Legible directamente** |
| `*.ama` | 1,8–14 MB | Magia `4B8E76D4`, 44,1 kHz | **Códec descifrado y verificado** (Anexo A, `ama2wav.c`) |
| `Intro.amv` | 12 MB | Magia `\0VMA` | AMV propio (§5.5) |
| `circle_56x56x8bit.raw`, `wheel_24x408x8bit.raw` | 3–10 KB | Alfa/índices 8 bit | Directo |

Los nombres de `Maps/0…10` corresponden a los **11 niveles** (6 capítulos de historia en 3 ciudades más extras; las ciudades de historia son Freedom, Los Francos y Corona).

**Lo que aún no se sabe:** el layout interno de cada `.dat`, el algoritmo bit a bit de `.ama`/`.amv` y el formato de `.lmd/.lmr`. Todos están implementados en el binario, así que son recuperables desde el desensamblado; no son criptografía, son formatos de compresión/serialización.

---

## 7. Contenido del juego [V]

- **Modos:** Story (6 capítulos en 3 ciudades: Freedom City, Los Francos, Corona City), Challenge (misiones aleatorias con objetivo de puntos) y Rampage (sin objetivo, con dificultad y marcadores por ciudad/dificultad).
- **Mecánicas:** multiplicador de bonus hasta ×4 (se resetea al morir), "irony bonus" por atropellar con su propio coche, nivel de búsqueda policial, misiones secretas por teléfonos y vehículos concretos, armas (puño, pistola, escopeta, minigun, lanzallamas, bazuca, granada, bomba), vehículos con daño visible.
- **Controles:** volante por **inclinación** (con sensibilidad/linealidad configurables), flechas adelante/atrás a la derecha, dos botones contextuales a la izquierda, pausa y rebobinado a inicio de misión, replays.
- **Idiomas:** inglés, francés, alemán, italiano, español, polaco (texto de instrucciones; la voz parece estar en inglés + textos localizados).
- **Extras:** perfiles de jugador, estadísticas, créditos, guardado de replays.

---

## 8. Riesgos y problemas conocidos

1. **Mucho ASM ARM a mano** (§5.3) que hay que reescribir en C para la ruta nativa. La sospecha de código automodificable **no se confirmó** (ver §5.3).
2. **Rendimiento:** el motor se diseñó para ~412 MHz ARM1176 con 26 MB de BSS. En móviles modernos la CPU sobra, pero un renderizador por software en C genérico (sin el ASM) será más lento; aún así, 480×320 es muy poco.
3. **Formatos propios sin documentación** (.ama, .amv, .lmd, .dat).
4. **Anti-tamper** (§5.8) hay que localizarlo y neutralizarlo.
5. **Determinismo y fixed-point:** la física/IA usan enteros y tablas (`_sin`, `_cos`, `arctan2`, `divide_table`); reescribir sin cuidado rompe replays y misiones. Los `.rec` sirven de test de regresión.
6. **Entrada:** el volante por acelerómetro y los toques deben remapearse a pantalla táctil de Android/iOS (resoluciones y aspect ratios muy distintos de 480×320).
7. **Legal:** Payback es obra comercial de Apex Designs; la música pertenece a artistas terceros. Para un port personal/preservación, lo prudente es que el port **cargue los datos del IPA original del usuario** y no redistribuir ni el binario ni los assets.

---

## 9. Viabilidad: Android

### Ruta A — Emular el binario ARMv6 + shims (HLE)  ·  ~75–80 % · esfuerzo bajo-medio
Cargar el Mach-O con un loader propio, emular la CPU (Unicorn/QEMU con modelo ARM1176) y **sustituir por código host los ~150 imports** (libc, AudioUnit, CoreGraphics, UIKit mínimo).
- ✅ La app tiene solo 3 clases ObjC y casi nada de sistema; el ASM se ejecuta sin tocarse.
- ✅ Mantiene el comportamiento idéntico (replays deterministas).
- ✅ Los móviles actuales emulan un ARM de 400 MHz sin problema con JIT del emulador.
- ⚠️ Hay que implementar el runtime ObjC mínimo (`objc_msgSend` y las 3 clases) o, mejor, **interceptar a nivel de símbolo** y llamar a funciones host (p. ej. `HW_DisplayFrame`, `HW_ReadButtons`, `_playbackCallback`).
- ⚠️ Posible uso de VFP en ~445 instrucciones: comprobar que el emulador lo soporte (o reemplazar esas funciones).
- ⚠️ Distribución: necesita el binario original → solo "trae tu propio IPA".

### Ruta B — Decompilar a C y recompilar (arm64/x86_64)  ·  ~65 % · esfuerzo alto
Ghidra (o radare2) sobre el binario sin cifrar y con símbolos; reescribir a C portable: (a) lógica, scripts y colisiones decompiladas, (b) **rasterizador y rutinas ASM reescritos en C** (o SIMD), (c) capa de plataforma con SDL2/NDK.
- ✅ Código nativo, mantenible, resolución arbitraria, sin emulador.
- ✅ Los símbolos hacen la decompilación mucho más fácil de lo habitual.
- ⚠️ Las rutinas ASM del rasterizador hay que reinterpretarlas (qué hace cada variante) y reescribirlas; sus parámetros están en `_AsmVars`, lo que ayuda.
- ⚠️ Es el trabajo más largo; la corrección se valida con los replays.

### Ruta C — Reimplementación desde cero (Godot, tu línea de BGR)  ·  ~40 % · esfuerzo muy alto
Leer los datos propios y recrear motor + misiones. Aquí el problema es que **las misiones son código**, no datos (§5.6), y que el render por cubos con lightmaps HDR no tiene equivalente directo. Solo compensa si el objetivo es un juego *distinto/mejorado*, no un port fiel.

**Veredicto Android:** viable. Para algo jugable pronto, **Ruta A**. Para un port definitivo, **Ruta B**; la **A sirve como oráculo** para comparar contra B.

---

## 10. Viabilidad: iOS moderno

**Hecho duro:** el IPA es **ARMv6 de 32 bits**. iOS 11 eliminó la ejecución de apps de 32 bits y los iPhone actuales ni siquiera tienen esa ISA. **Instalarlo tal cual: 0 %.**

### Ruta B (decompilar a C y recompilar para arm64) · ~65 %
Es **exactamente el mismo trabajo que en Android** y el código resultante vale para ambos. La capa de plataforma se haría con Metal/CoreGraphics + AVAudioEngine/AudioUnit (de hecho el original ya usaba AudioUnit y CoreGraphics, así que el *shape* de la capa de plataforma coincide).
- ✅ Sin restricciones de JIT; código nativo arm64.
- ⚠️ Publicar en App Store requiere cuenta de desarrollador y resolver el tema de derechos; por sideload (AltStore, etc.) es más sencillo.

### Ruta A (emular el binario) · ~45–50 %
- ⚠️ **iOS prohíbe JIT** a apps normales (solo con entitlement de depuración/sideload con JIT habilitado). Con un **intérprete puro** de ARMv6 el rendimiento es el dudoso: el original necesitaba ~400 MHz reales de CPU; un intérprete puro en un A-series moderno rendirá de forma justa. Probable con frame-skip o resolución reducida.
- ✅ Funciona perfecto como herramienta de desarrollo en un Mac/PC, pero no es la vía recomendable para publicar.

**Veredicto iOS moderno:** viable **solo recompilando** (Ruta B). La emulación es un puente de pruebas, no un producto.

---

## 11. Plan recomendado por fases

| Fase | Objetivo | Resultado |
|---|---|---|
| 0 | Análisis estático en Termux (radare2 + llvm + capstone): símbolos, xrefs, desensamblado de `MainLoop`, `LoadMap`, `AMA_Decode`, `DAT_ReadBits`; localizar el anti-tamper (`Qbzcbdl`) | Mapa del programa (hecho en parte) |
| 1 | Prototipo de emulación (Unicorn ARM1176): loader Mach-O, shims de libc/Audio/CG/UIKit, framebuffer a pantalla, toques a `touch*`, acelerómetro simulado | Menú del juego en pantalla en el PC; luego en Android |
| 2 | Playback: audio (`_playbackCallback` → AAudio/Oboe/OpenSL), guardado en almacenamiento de la app | Jugable en Android con IPA del usuario |
| 3 | Especificar formatos: `.dat`, `.csr/.lmd/.lmr`, `.ama`, `.amv` (volcar con la propia emulación y validar) | Herramientas de extracción (decodificadores a WAV/PNG/OBJ) |
| 4 | Decompilación: pasar `MainLoop`, lógica, scripts a C; reescribir ASM en C; capa SDL/NDK | Binario nativo Android + iOS arm64 |
| 5 | Validación con replays `.rec` (comparar contra la Ruta A), controles táctiles, ajuste de pantalla | Port estable |

---

## 12. Qué está verificado y qué no

**Verificado en el IPA:** estructura completa de ficheros y tamaños, Info.plist/Entitlements, arquitectura armv6, ausencia de cifrado, ARM puro sin Thumb, librerías y segmentos, 880 símbolos importados, 2.402+ símbolos de `__text`, cadenas, textos de instrucciones, playlist, magias de `.ama`/`.amv`, prefijo de longitud de los `.dat`, tamaños de `.csr`, imágenes `.raw` sin cabecera.

**Inferido (hay que confirmar):** linaje GBA/GP2X, que el bloque de plantillas de instrucciones sea código muerto, que `.csr` sea un mapa 128×128 de u16, el significado de cada `.dat`, el formato exacto de AMA/AMV, el anti-tamper, y las dimensiones de los `.raw`.

**No se ha hecho:** desensamblado/decompilación del código, decodificar audio/vídeo/mapas, ejecutar el binario. Las probabilidades de §1, §9 y §10 son **estimaciones mías**, no mediciones.

---

## 13. Próximos pasos sugeridos

1. Desensamblar `DAT_ReadBits`, `LoadMap` y `HDR_DecodeDCT` para especificar `.lmd/.lmr` (el bit reader de `DAT_ReadBits` ya está localizado).
2. Escribir un **extractor** del IPA que vuelque textos, imágenes `.raw`→PNG y la playlist, y empezar a documentar `.dat`.
3. Decidir ruta: **A** (rápido, prueba de concepto) o **B** (port definitivo). Mi recomendación: empezar por A para tener un oráculo y luego migrar a B.

---

*Generado a partir del análisis estático del IPA. Comandos usados: `unzip -l`, `plistlib`, `lief` (Mach-O), `strings`, lectura hexadecimal de cabeceras.*

---

## Anexo A — Códec de audio `.ama` (reconstruido del desensamblado) [V]

Fuente: `AMA_ReadBits`, `AMA_Stream_Thread`, `AMA_DecodeMono`, `AMA_DecodeStereo`, `AMA_Decode` y las tablas en `0x71ea8–0x71ec0`. Implementación de referencia: **`ama2wav.c`** (C99, sin dependencias salvo libm).

**Contenedor.** El fichero es una secuencia de palabras de 32 bits *little-endian*; los bits se leen **de MSB a LSB** dentro de cada palabra.

| Campo | Bits | Valor |
|---|---|---|
| Magia | 32 | `0x4B8E76D4` |
| Versión | 16 | 0 (otra versión → error `AMA: Wrong version...`) |
| Canales − 1 | 8 | 0 = mono, 1 = estéreo |
| Frecuencia | 24 | 44100 en todos los ficheros del IPA |
| Nº de muestras (por canal) | 32 | |
| Datos | resto | flujo de códigos |

**Decodificación (modulación delta con cuantificador cuadrático).** Estado por canal: un predictor `p` y un índice `i`, ambos a 0 al empezar.

1. Leer un código de longitud variable `v` (0..28):
   - leer 2 bits `c`; si `c≠3` → `v = [0,1,28][c]`;
   - si no, leer 3 bits `c`; si `c≠7` → `v = [2,27,3,26,4,25,5][c]`;
   - si no, leer 3 bits `c`; si `c≠7` → `v = [24,6,23,7,22,8,21][c]`;
   - si no, leer 4 bits `c` → `v = c + 9`.
2. `i += v; if (i > 14) i -= 29;` (aritmética módulo 29, i ∈ [−14, 14]).
3. `p += sign(i) · (i² << 6)` (con `sign(0)=+`, que suma 0).
4. **Mono:** `p` se satura a [−32768, 32767] y esa es la muestra.
   **Estéreo:** hay dos predictores (`p0` "medio", `p1` "lado") con su propio `i`; se lee primero el código del medio y luego el del lado. Salida: `L = sat(p0 + p1)`, `R = sat(p0 − p1)`. Aquí los predictores **no** se saturan, solo la salida.

**Reproducción en el original.** `AMA_Decode` reconvierte a 16 bit estéreo entrelazado y, si la frecuencia fuese 22.050 Hz (`0x5622`), interpola ×2; todos los ficheros del IPA son 44.100 Hz, así que esa rama no se usa.

**Verificación (no he podido escuchar el audio; la evidencia es estadística):**
- De **527** ficheros `.ama`: **506 decodifican** y los otros **21 son ficheros de 0 bytes** en el IPA (`Speech/10-3`, `10-20` … `10-39`), no fallos del decodificador.
- En los 506, tras decodificar el nº de muestras declarado, el puntero de bits queda a **1–4 bytes del final del fichero**, sin una sola excepción. Un error en cualquier tabla o regla desincronizaría el flujo mucho antes.
- Espectros coherentes con audio real: >97 % de la energía por debajo de 4 kHz y casi nada sobre 16 kHz; la diferencia media entre muestras es 0,16–0,31 veces el RMS (el ruido blanco daría 1,41).
- Totales: 487 pistas mono + 19 estéreo, ≈ 112 min de audio (voces + música + intro).
- Intro: `Intro.ama` = 72,0 s mono (el vídeo `.amv` es aparte).

**Uso:**
```bash
clang -O2 -o ama2wav ama2wav.c -lm      # en Termux: pkg install clang
./ama2wav "Why Live_Anomos.ama" salida.wav
```

---

## Anexo B — Prototipo de emulación: el binario original arranca y carga niveles [V]

Para pasar de estimar a medir, he montado un **arnés con Unicorn (CPU ARM1176)** que carga el Mach-O `Payback` tal cual y ejecuta sus funciones reales, con shims en Python solo para las importaciones de libc. Código en `payback_tools/` (`emu.py`, `run_loadmap.py`, `bench.py`, `armdis.py`).

**Qué se ha conseguido**
- Se mapean los segmentos del Mach-O (TEXT, DATA y ~26 MB de BSS) y se enganchan los stubs de importación por dirección. El juego usa muy pocas: `sprintf`, `fopen`, `fread`, `fclose`, `stat`, `malloc`, `free`, `memcpy`, `memset`, `printf`. Con ellas basta.
- **`LoadAdditional` ×7** (los siete `.dat`) funciona sin tocar nada. Su desensamblado confirma el marco del formato: lee un `uint32` de longitud L, hace `malloc(L+3)`, lo pone a cero y lee L bytes. Los siete ficheros cumplen `longitud = tamaño − 4` (comprobado con `assert`).
- **`LoadMap(n)` se ejecuta con éxito para los 11 niveles (0–10)**: abre `N.csr`, `N.lmr` y `N.lmd`, y carga el fondo `day.raw` o `night.raw`. El nivel 2 elige `night.raw`, así que es un nivel nocturno.
- Solo he omitido dos funciones de audio (`MOD_Stop`, `MOD_SetVolume`). `ReadMapLighting`, `LoadRouting`, `ResetTriggers` y `SetObjectNight` corren con el código original.
- Dos pasos para llegar ahí: `LoadMap` falla si antes no se han cargado los `.dat`, porque el índice del `.csr` apunta a una tabla que `LoadAdditional` reserva con `malloc`. Y la ruta base sale de una variable global (`[0x30ea44]`) que hay que rellenar con el directorio de `Payback.app`.

**Rendimiento medido (solo en el sandbox x86; no es un dato de Android)**
- `ReadMapLighting` ejecuta 757.982 instrucciones ARM y el arnés las mueve a **~470 MIPS** (Xeon 2,3 GHz, un núcleo, JIT de Unicorn).
- Una primera medición dio solo 3 MIPS por un error mío: había enganchado un callback de Python a *cada* instrucción. Con el hook limitado a los stubs, la velocidad se multiplica por ~150.
- Referencia del original: un ARM1176 a 412 MHz ejecuta como mucho unos 300–400 MIPS. Es decir, en esta máquina la emulación iría a un ritmo comparable al de un iPhone original. **(Corregido en el Anexo E: esa cifra era un mejor caso, de código casi sin accesos a memoria.)**
- **Lo que no sé:** cómo rinde Unicorn en un móvil Android arm64 (suele ser más lento que en x86 de servidor) ni cuánta CPU consume el juego por fotograma. Habría que medir `MainLoop` con el renderizador activo.
- Mitigación disponible: como el arnés intercepta por dirección, las rutinas más pesadas (`Tmap*`, `Genlock*`, `HDR_*`) se pueden **sustituir por versiones nativas en C** sin tocar el resto.

**Intento de fotograma completo (estado: no conseguido).** `payback_tools/render_frame.py` replica el arranque de `OrigMain` (HW_Init, FONT_Init, InitObjectList, HDR_Init, InitTextureRemap, InitAll, CreateObject, InitCubeTextureList, LoadMap, buffers de pantalla). Todos esos pasos terminan bien. Dos hallazgos útiles:
- El juego pinta en `_screen_buffers` (`0x3ab3ec`, 480×320) y `HW_DrawView` lo rota con `Rotate480x320` a un búfer 32 bpp que reserva la parte Objective-C (`ImageProducer32bit`), no el código C.
- `DrawView` y `RenderMap` fallan al leer `obj[0]`, que es nulo: **la lista de objetos (jugador, vista) la crea el flujo de inicio de nivel**, que no he replicado. Falta reproducir esa ruta (`SetSelectedCity`, `InitScript_*`, `SetRestartPoint`…). No he medido por tanto el coste de un fotograma, y la estimación de rendimiento en móvil sigue sin base.

**Corrección a un punto anterior.** `DAT_ReadBits`/`DAT_Read1Bit` no son exclusivos del vídeo: son el lector de bits genérico (llaman a `AMV_Stream_GetNextBuffer` solo al agotar el búfer) y también se usan para analizar `.lmr`.

**Datos nuevos de `.dat` y mapas:** ver las filas actualizadas de la tabla de §6.

**Efecto en la calibración.** Subo la ruta de emulación de ~75–80 % a **~80–85 %** para Android porque lo que podía fallar a priori (cargar el binario, resolver importaciones, ejecutar la carga de niveles real) ya funciona. El riesgo que queda es el rendimiento en móvil y el render/entrada, que aún no he probado.

---

## Anexo C — Cubes.dat y .csr: formato descifrado y verificado

**Cómo se llegó.** Primero con el desensamblado de `LoadMap` (3 subregistros de 20 B por registro) y después, ya con el formato de mapas del Amiga/Mac documentado en el repositorio `btpf/re-payback` (ver Anexo D), se identificaron los campos y se comprobaron con los datos. El resultado se dibuja correctamente (`mapa_0.png`, `mapa_2.png`, `atlas_texturas_cubo.png`).

**`Maps/N.csr`** = 128 × 128 `uint16`: cada celda es el índice de una **pila de cubos** en `Cubes.dat` (21.715 pilas deduplicadas, compartidas entre los 11 mapas).

**Pila (60 B)** = **3 cubos de 20 B, de abajo arriba**. Cada cubo (little-endian):

| Offset | Tipo | Significado | Comprobación con los 65.145 cubos |
|---|---|---|---|
| +0 | u8 | rotación (256 = vuelta completa) | rango 0–255 |
| +1 | u8 | escenería (1-based, 0 = ninguna): farola, árbol, caja, teléfono… | máx. 36 (la tabla de escenería del juego tiene 36 entradas) |
| +2 | u8 | `special` (5 bits): contenido de caja, semáforo, punto de inicio, nº de teléfono | máx. 25 (≤ 31) |
| +3 | u8 | flags: 0x01/02/04/08 el tráfico sale N/E/S/W, 0x10 recto, 0x20 peatones, 0x40 barricada | máx. 136 (0x88); **1.536 cubos tienen el bit 0x80**, que el repositorio documenta como casi sin uso (diferencia con el Amiga/Mac; ver abajo) |
| +4 | i16 | altura 1 | 256 en 43.110 cubos (suelo = 256) |
| +6 | i16 | altura 2 | 256 en 43.148 |
| +8 | u8 | pendiente: 0 Off, 1 Flat, 2 Vert, 3 Horiz, 4 RVert, 5 RHoriz | valores exactamente 0–5 |
| +9 | u8 | **sin determinar**: múltiplos de 16 frecuentes (0, 224, 128, 96, 16, 32, 160…); ¿nivel de luz? | — |
| +10, +12, +14, +16, +18 | 5 × u16 | caras: superior, norte, este, sur, oeste. Cada una = `flip<<15 \| tipo<<12 \| textura` | tipos 0–4 exactamente (0 Off, 1 Normal, 2 Genlock, 3 Alpha 50 %, 4 Reflect/agua); textura máx. 589 |

Comprobaciones cruzadas que lo sostienen: los **30.543 cubos con pendiente Off tienen cara superior vacía en el 100 % de los casos**; los tipos de cara caen todos en 0–4; las 590 texturas (índice máx. 589) cuadran con `CubeTextureData.dat`; y la paleta de `_MainPaletteRGB32` produce colores coherentes (carreteras grises con marcas, hierba verde, tejados rojos, campo de fútbol). La renderización cenital reconoce estadio, aparcamientos, iglesia con cruz y río.

**Texturas (`CubeTextureData.dat`):** 590 × (64×64, 8 bpp indexado) + 64 B de cola. La cola (valores ~117–137, suave) es coherente con los "64 bytes extra" que el repositorio documenta para la textura de agua `#Water` (mapa de difusión) [I].

**Paleta:** está en el ejecutable, `_MainPaletteRGB32` @ `0x285fa4`: `u32 0x01000000` + 256 × (R, G, B) como `u32` con el valor en el **byte alto**. Es el mismo esquema de `LoadRGB32` que describe el repositorio para la versión Amiga/Mac.

**Diferencias respecto al formato Amiga/Mac (`.map`):** el Amiga guarda cada mapa como cubos de tamaño variable (2, 8 o 16 B) con alturas `i8`; el IPA usa una **tabla global de pilas de tamaño fijo** con alturas `i16` ya multiplicadas, y una referencia por celda. Es la misma información en otra serialización. La versión de iOS tiene además **11 mapas** (el Amiga/Mac tiene 3 ciudades más mapas de usuario) y el mapa 2 es nocturno en ambos.

**Pendiente:** byte +9; significado del bit 0x80 en estos datos; `ObjTexData`, `PointData`, `FaceData` (modelos de objetos; el repositorio documenta el formato `.Obj` Amiga, que es texto, y el del IPA es binario); `MapRouteData` y `.lmd/.lmr`.

---

## Anexo D — El repositorio `btpf/re-payback` y qué cambia en la viabilidad

**Qué es.** Una reimplementación en **Rust con Bevy** de Payback, hecha por ingeniería inversa de las versiones **Amiga (68k) y Mac (OS X / OS 9)**, no de la de iOS. Según su README: jugable de principio a fin (6 niveles de historia, Rampage, 2–4 jugadores a pantalla partida, repeticiones, guardados, menús, HUD, sonido), con render por software y por hardware, y compilación a WebAssembly. Las notas de ingeniería inversa describen cada subsistema (render, vehículos, personas, combate/policía, scripts de misión, formatos) citando la función original.

**Qué he aprovechado.** Su documento de formatos de datos (`docs/formats.md`) fue lo que permitió descifrar `Cubes.dat` y `.csr` en un paso (Anexo C). El resto de sus notas (física de vehículos, IA, policía, scripts de misión) describen el comportamiento de funciones que en tu binario existen con nombres idénticos (`LoadMap`, `DrawMap`, `LoadRouting` y los `InitScript_*`; comprobado con los símbolos). **Coincidencia parcial:** de los 8 nombres de función que el README y las notas citan explícitamente, solo 3 existen tal cual en el IPA (`LoadMap`, `DrawMap`, `LoadRouting`); `InitRouting`, `Obj_Load`, `Obj_Init`, `GetCubeTexture` y `DoSetupColourLookup` no aparecen (hay otros como `CalcColourLUT`). Es decir, la versión de iOS comparte linaje con el código Mac OS X, pero **no** se puede tratar su tabla de símbolos como un mapa 1:1.

**Lo que NO es.** No usa los datos del IPA: necesita el CD de Amiga y/o el `.toast` de Mac. No contiene el audio `.ama`, las voces de la versión iOS (507 ficheros), el vídeo `.amv`, los lightmaps HDR (`.lmd/.lmr`), los 8 mapas adicionales ni los controles táctiles/inclinación. No incluye datos del juego ni código decompilado (lo declara en su sección legal), y **no he visto ningún fichero de licencia** en el listado del repositorio.

**Nueva ruta D — adaptar re-payback a los datos del IPA y compilarlo para móvil.**
- Ventaja: la lógica de juego (conducción, IA, policía, armas, misiones) ya está reimplementada y probada, así que el trabajo se reduce a **parsers de los formatos del IPA** (cubos y mapas ya hechos; faltan modelos, rutas, lightmaps) y a la capa móvil.
- Bevy tiene soporte de Android e iOS, pero **no he comprobado que este proyecto compile ni rinda en móvil**, ni cómo gestionaría entrada táctil.
- Riesgos: (1) sin licencia visible, reutilizar su código requiere permiso del autor; (2) es una reimplementación *de comportamiento*, no idéntica al juego de iOS; (3) rinde para Amiga/Mac, y las diferencias de iOS (HDR, voces, mapas) no están.
- Estimación (mía, sin medir): ~50 % de llegar a jugable en Android con datos del IPA si el autor lo permite, 3–6 meses. Como **referencia para entender la lógica** del binario de iOS es muy valiosa (cualquier ruta se beneficia).

**Calibración revisada (resumen):**

| Ruta | Probabilidad [E] | Comentario |
|---|---|---|
| A. Emular el binario original + shims | ~80–85 % | Mantiene el juego idéntico; falta medir rendimiento en móvil y ejecutar un fotograma |
| B. Decompilar a C | ~65 % | Más trabajo; ahora más fácil de verificar con las notas del repositorio |
| C. Reimplementar desde cero | ~40 % | Pierde sentido como opción propia: ya existe re-payback |
| D. Adaptar re-payback | ~50 % | Depende de licencia/permiso y de la compilación móvil |

**Mejor estrategia combinada (mi recomendación):** A como producto fiel y oráculo de pruebas; el repositorio como documentación de la lógica; y los parsers del Anexo C reutilizables en cualquier ruta (ya se pueden dibujar los mapas sin emulador).

---

## Anexo E — El juego real arranca en el emulador: fotogramas, coste y plan de rendimiento [V]

**Hito.** Ejecutando `OrigMain` (el bucle real del juego) en el arnés, sin reconstruir a mano el inicio, el juego recorre su inicialización completa (7 `.dat`, fuentes, HDR, mapa 2 con su fondo nocturno, perfiles) y **dibuja fotogramas reales** en el búfer `_screen_buffers` (480×320). Primera pantalla capturada: la de **calibración del acelerómetro** de la primera ejecución, con el logotipo, el título "calibrate", las instrucciones y los botones RECALIBRATE y DONE sobre el fondo de la ciudad teñido de azul (`captura_menu_calibracion.png`, `frames/`). Ahí participan el texturizado de triángulos, el desenfoque HDR, las fuentes y los menús del juego original. Esto es un fotograma de verdad, no una reconstrucción.

**Formato del framebuffer:** 15 bits **RGB555** (`HW_screen15`), 480×320, `u16` little-endian. Decodificarlo como RGB565 da verdes y ruido; es un error fácil de cometer.

**Qué hizo falta para llegar aquí** (todo en `payback_tools/emu.py`): reloj virtual para `gettimeofday`; escritura de ficheros en una carpeta `Documents` falsa (`/tmp/payback_docs`) para los perfiles y `.ini`; `fgets`/`fwrite`/`opendir` y similares; **shims de la división de libgcc** (`__divsi3`, `__modsi3`, `__udivdi3`…); y activar la FPU VFP (`CPACR` y `FPEXC`), porque el juego usa unas pocas instrucciones de coma flotante. `HW_DrawView` se sustituye por un gancho que captura el búfer, ya que en el original lo completa el hilo de la interfaz.

**Coste medido de un fotograma del menú**

| Dato | Valor |
|---|---|
| Instrucciones ARM por fotograma | **3,5 M** (media de 10 fotogramas, contadas bloque a bloque) |
| Presupuesto a 30 fps de un ARM1176 a 412 MHz (IPC ≈ 0,7) | ≈ 9,6 M |
| Tiempo de pared por fotograma en este Unicorn | ≈ 0,09 s (≈ 11 fps) |
| Velocidad efectiva del emulador en este código | **≈ 35–40 MIPS** |

El juego, por tanto, necesita menos de la mitad del presupuesto de la CPU original en pantallas de menú. Los fotogramas de partida (mapa 3D con coches y peatones) costarán más; **no los he medido**.

**Corrección importante a una medida anterior.** Los "~470 MIPS" del Anexo B salían de `ReadMapLighting`, un bucle que casi no accede a memoria. Un microbenchmark aislado (`payback_tools/ubench_unicorn.py`) da en este entorno: **~2.500 MIPS** para un bucle solo de registros, pero **~35–50 MIPS** para cualquier bucle con `ldr/str`, `ldrb/strb` o `ldrh/strh` (≈22 MIPS si el acceso es desalineado), y ~76 MIPS con el modo de TLB virtual de Unicorn. Ni el mapeo de la memoria (una región RWX o separada) ni el tamaño del búfer de traducción cambian el resultado. No sé si es una limitación de Unicorn 2.1.4 o de este sandbox sin aceleración. Por eso **la velocidad de la emulación no se puede extrapolar a un móvil** con estos números.

**Dónde se va el tiempo (perfil por función, 6 fotogramas del menú)**

| Rutina | % de instrucciones | Tipo |
|---|---|---|
| `TmapFullNoClip*` / `TmapFullClip*` (texturizado de triángulos) | ≈ 31 % | ASM |
| `HDR_To16Bit_BlurHQ`, `HDR_RescaleBufferHQ`, `HDR_StrongBlurHQ`, `HDR_ShadeTexture` | ≈ 41 % | ASM |
| `FONT_DrawChar_AnyAlpha`, `FONT_DrawChar_Alpha16` | ≈ 12 % | ASM |
| `MENU_RenderBG`, `DrawAffineTriangle` y el resto | ≈ 16 % | C/otros |

Con el perfil por tiempo real (rodajas de 200.000 instrucciones) el texturizado `TmapFullNoClip_start_loop` por sí solo se lleva ≈ 29 % del tiempo, con solo ≈ 20 MIPS.

**Conclusión de ingeniería.** Alrededor del **84 % de las instrucciones están en unas ocho rutinas ensamblador hoja** con interfaz simple (parámetros en `_AsmVars`). Sustituirlas por C nativo mediante el mismo mecanismo de enganche por dirección que ya usa el arnés dejaría en el emulador solo ~0,6 M instrucciones por fotograma. Con la velocidad más pesimista medida (~35 MIPS) eso son ≈ 17 ms por fotograma, y el C nativo del texturizado y del desenfoque en un móvil es trivial. Esta es la vía de rendimiento que propongo, y no depende de lo rápido que sea Unicorn. Cada sustitución se puede validar comparando su salida píxel a píxel con la del código original emulado, porque el juego es determinista.

**Calibración.** Mantengo la emulación para Android en **~80–85 %**, ahora con base más sólida: el juego real arranca y dibuja. Lo que queda sin demostrar es una partida con la ciudad en 3D y la entrada (toque y acelerómetro).

**Pendiente inmediato:** localizar las variables de toque/acelerómetro para pulsar DONE y llegar al menú principal y a un nivel; medir un fotograma de juego; y reimplementar en C una rutina hoja (por ejemplo `FONT_DrawChar_AnyAlpha`) como prueba de concepto de la sustitución.

---

## Anexo F — Menús, entrada y una partida real en el emulador [V]

**Hito.** Con toques simulados, el juego original recorre su flujo completo hasta **jugar el nivel 1** y dibuja la ciudad en 3D (`captura_partida_freedom_city.png`): árboles con sombras, un estanque, un edificio con tejado de ladrillo, el personaje, el HUD (puntuación `00000000 x1`, vidas `x5`, corazones, radar), los botones táctiles (PUNCH, ENTER VEHICLE, flechas) y el mensaje "Welcome to Payback." con el icono del teléfono.

**Flujo recorrido (coordenadas de pantalla 480×320):**

| Pantalla | Acción | Coordenadas |
|---|---|---|
| Calibración (solo si no existe `Payback.ini`) | DONE | (240, 212) |
| Crear perfil (nombre por defecto TRAVIS) | DONE | (240, 230) |
| Menú principal: PLAY, PROFILE, INSTRUCTIONS, OPTIONS, EXTRAS | PLAY | (240, 102) |
| Menú de juego: STORY, CHALLENGE, RAMPAGE, LOAD GAME | STORY | (240, 120) |
| Misión "1. READY OR NOT", Freedom City (oro 0:08, plata 0:12) | PLAY | (240, 220) |

Los menús coinciden con lo descrito en §7 (modos Story, Challenge, Rampage).

**Entrada: variables que rellena `-[Display touchesBegan:withEvent:]`** (las he escrito directamente, sin pasar por Objective-C):

| Variable | Dirección |
|---|---|
| `touchValid[5]` (bytes, un hueco por dedo) | `0x3143cd` |
| posiciones X e Y | arrays cuyos punteros están en `0x3143f4` y `0x3143f8` |
| `num_valid_touches` | `0x3143d4` |
| `lastTouchNew` / `lastTouchX` / `lastTouchY` / `touching` | `0x3143e4` / `0x3143ec` / `0x3143e8` / `0x3143e0` |
| acelerómetro `accel_x/y/z` (sin usar todavía) | `0x30ea6c` / `0x30ea68` / `0x30ea64` |

Basta con poner el dedo 0 como válido en esas variables, mantenerlo unos fotogramas y soltarlo. Código en `payback_tools/play_input.py`.

**Detalles de ejecución que importan para un port**
- **Vídeo y audio:** el juego lanza hilos de streaming (`AMV_Stream_Open`, `AMA_Open`) y espera datos de ellos. Si el hilo no corre, el juego se queda en un bucle de `sched_yield` (medí 2,8 millones de llamadas). Un port debe ejecutar esos hilos o saltarse el vídeo y la música.
- **Primera ejecución frente a ejecuciones siguientes:** sin `Payback.ini` pasa por la calibración y el perfil; con él va directo al menú principal.
- **Carga de nivel:** `LoadMap` lee el fondo `day.raw`/`night.raw` byte a byte con `fread` (≈ 460.000 llamadas). En el emulador, con un shim en Python, eso tarda ~21 s; en un port nativo es irrelevante, pero conviene leerlo de una vez.

**Coste medido de un fotograma de partida** (fotogramas 230–240, jugador parado en Freedom City):

| Dato | Valor |
|---|---|
| Instrucciones ARM por fotograma | **4,06 M** (frente a 3,5 M del menú y a un presupuesto de ~9,6 M a 30 fps en un ARM1176 de 412 MHz) |
| Tiempo de pared en este Unicorn | ≈ 0,108 s por fotograma (≈ 38 MIPS, ver Anexo E) |

Es un fotograma en reposo: **con tráfico, peatones y combate costará más**, y eso no lo he medido.

**Perfil por rutina en partida**

| Rutina | % de instrucciones |
|---|---|
| `HDR_To16Bit_loop` (paso del búfer HDR a 16 bits) | **39,5 %** |
| `TmapFullNoClip*` / `TmapFullClip*` (texturizado) | ≈ 21 % |
| `FlatGenlock`, `GenlockFullNoClip`, `DrawAffineTriangleGenlockedFlat` | ≈ 7 % |
| `HDR_ShadeTexture`, `HDR_RescaleBuffer`, `HDR_StrongBlur*`, fuentes, botones | ≈ 12 % |

**Conclusión.** Una sola rutina (`HDR_To16Bit_loop`) concentra el 40 % de las instrucciones, y las rutinas ensamblador hoja suman en total ≈ 80 %. Sustituir `HDR_To16Bit_loop` por C nativo parecía la optimización de mejor relación esfuerzo/ganancia, **pero esa lectura se basaba en la cuota de instrucciones; en tiempo real pesa bastante menos (ver Anexo G)**, y el texturizado es el candidato principal. La validación es la misma de siempre: comparar píxel a píxel con el código original emulado.

**Calibración.** Subo la emulación para Android a **~85 %**, porque ya está demostrado que el juego real recorre menús, carga un nivel y dibuja la partida. Lo que queda por demostrar es: el rendimiento en un móvil real, una partida con acción (coche, tráfico, policía), el audio, y el acelerómetro como volante.

---

## Anexo G — Traductor ARM→C validado, y coste de fotogramas en otros escenarios

### G.1 Traductor automático `arm2c.py` (recompilación estática de rutinas)

En lugar de reescribir a mano las rutinas ensamblador, `payback_tools/arm2c.py` **traduce cada instrucción ARM a una sentencia C** (las ramas a `goto`, la memoria a `LD32/ST32`) y genera un fichero `.c` que se compila a código nativo. Es una traducción 1:1, no legible, pero **idéntica al original por construcción y comprobable**. Soporta: aritmética y lógica (con variantes `S`), comparaciones, desplazamientos, `mul/mla`, ejecución condicional, `ldr/str` en todas sus formas (incluida la post-indexada y la sin signo/con signo), `ldm/stm/push/pop`, ramas condicionales, **saltos calculados con `bx lr`** (despachador `switch`) y uso de `pc` como operando. No soporta todavía `bl` (llamadas), `adc/sbc`, desplazamientos por registro ni el *carry* exacto de las operaciones lógicas con `S`.

### G.2 Validación diferencial en el juego real

`payback_tools/validate_lift.py` ejecuta el juego (menús → Story → nivel 1), guarda **toda la memoria (29 MB) antes y después** de cada llamada a la rutina original en el emulador, ejecuta mi C sobre la copia de «antes» y compara byte a byte con el «después».

| Rutina | Instr. ARM | Líneas de C | Llamadas validadas | Diferencias | Llamadas por fotograma |
|---|---|---|---|---|---|
| `HDR_To16Bit` | 769 | 898 | 3 (modifican 235–307 K bytes cada una) | **0** | 1 |
| `HDR_StrongBlur` | 893 | 1.321 | 3 (≈ 67–72 K bytes) | **0** | 1 |
| `TmapFullNoClip` | 115 | 275 | 3 (argumentos distintos; pasan por el salto calculado) | **0** | 206–538 |

Resultado: **todas las llamadas son idénticas bit a bit**. `HDR_To16Bit` se volvió a validar tras ampliar el traductor, como prueba de regresión.

**Límites de esta validación:** son solo 3 llamadas por rutina, capturadas en un único escenario (nivel 1 en reposo), y en `HDR_To16Bit` los argumentos de registro fueron los mismos en todas (varió el contenido de la memoria). Falta ejercitar noche/día, otros niveles y entrada de más situaciones. `TmapFullNoClip` tiene una variante con recorte (`TmapFullClip`) sin traducir todavía.

**Velocidad** (este sandbox x86, `gcc -O2`, sin SIMD):

| Rutina | Emulador | C nativo | Cociente |
|---|---|---|---|
| `HDR_To16Bit` | 5,4–8,8 ms por llamada | 0,32–0,48 ms | ×14–20 |
| `HDR_StrongBlur` | 0,8–1,2 ms | 0,05–0,06 ms | ×16–23 |
| `TmapFullNoClip` | — | ≈ 4 µs por llamada | **cociente no fiable**: mi gancho de salida salta en cada fila del bucle y suma sobrecarga de Python al lado del emulador |

### G.3 Corrección de mi perfil por tiempo

El perfil por rodajas de instrucciones (Anexos E y F) daba a `HDR_To16Bit` ≈ 24 % del tiempo. **Medido directamente es ≈ 6–8 ms de ~110 ms por fotograma (≈ 6 %)**: esa rutina emula a unos 260 MIPS, no a los 57 que sugería el muestreo. La causa más probable es un coste fijo de cada `emu_start` (≈ 0,5 ms) que penaliza a las rutinas rápidas; no está comprobada del todo. Consecuencia: **el cuello de botella real en tiempo es el texturizado**, que ocupa un ≈ 21 % de las instrucciones pero a ~20 MIPS (acceso intensivo a memoria).

**Estimación de ahorro** (mía, no medida de extremo a extremo): `TmapFullNoClip`, `HDR_To16Bit` y `HDR_StrongBlur` suman del orden del 35–45 % del tiempo de un fotograma (Tmap ≈ 0,7 M instr/fotograma a ~20 MIPS ≈ 35 ms, más ≈ 7 ms de las dos HDR). Pasarlas a nativo recuperaría esa parte, y el resto seguiría en el emulador.

### G.4 Cobertura del traductor sobre todo el binario

De **346.911 palabras de código decodificadas**, el **93,7 %** usa mnemónicos que el traductor ya conoce. La cifra es orientativa y optimista por dos motivos: cuenta como código algunas palabras de datos, y mide el mnemónico, no todas las formas de operando. Los huecos reales son:

| Hueco | Nº aprox. | Nota |
|---|---|---|
| `bl` (llamadas directas) | 12.785 | Sencillo: convertir a llamadas C entre rutinas traducidas |
| `blx` (llamadas indirectas) | 134 | Requiere tabla de destinos |
| Saltos por tabla (`ldr pc, [pc, rN, lsl #2]`) | ≈ 210 | No cuentan en la cifra anterior; hay que leer las tablas del binario |
| `sxtb/sxth/uxtb/uxth`, `mlas`, `smulbb`, `stmdb/ldmib` | ≈ 1.300 en total | Familias pequeñas |
| Coma flotante VFP | ≈ 445 | Pocas instrucciones y ejecutadas casi nunca |
| `svc`, `cdp`, `ldcl`, `mrc`, `stcl`, `vhadd` | cientos | **Casi seguro datos mal decodificados**, no código |

### G.5 Nueva ruta E — recompilación estática automática

Con el traductor validado en ≈ 1.800 instrucciones reales, tiene sentido plantear traducir **todo el binario** a C en vez de decompilarlo a mano (ruta B). Ventajas: no hay reescritura manual, la corrección se comprueba con la misma validación diferencial, y el resultado es nativo en arm64 (Android e iOS moderno) sin emulador ni JIT, lo que además evita el problema de JIT en iOS. Riesgos: los saltos por tabla y los indirectos, la coma flotante, que las llamadas necesitan un convenio común de registros, y que el resultado es una **obra derivada del binario**: solo es adecuado trabajando con tu propio IPA y sin redistribuirlo. **Estimación mía (sin medir): ~65–70 % de llegar a algo jugable, 3–6 meses.** No he traducido más que las tres rutinas citadas.

### G.6 Coste por fotograma en distintos escenarios (instrucciones ARM por fotograma)

| Escenario | M instr/fotograma | Observaciones |
|---|---|---|
| Menú (calibración) | 3,50 | Anexo E |
| Nivel 1, jugador parado | 4,06 | Anexo F |
| Nivel 1, andando junto a una calle | 3,75 | Calle, edificio, valla y árbol |
| Rampage, inicio (calle con sombras) | 4,23 | `GroundAlphaDark` ≈ 13 % por las sombras sobre el suelo |
| Rampage, parque con aviso "answer the phone" | 4,46 | Las fuentes suben al ≈ 7,7 % |

Presupuesto de referencia: ≈ 9,6 M a 30 fps en un ARM1176 a 412 MHz. **En ninguno de los fotogramas medidos había coches, enemigos ni policía en pantalla**, así que sigue sin haber dato del peor caso. Me habría hecho falta llevar al jugador hasta un vehículo, lo que a ciegas era muy lento (el nivel 1 es de puntos, sin coches cerca del inicio).

### G.7 Pendiente

Traducir y validar `TmapFullClip`, `FlatGenlock`, `GenlockFullNoClip`, `GroundAlphaDark`, `FONT_DrawChar_*`, `HW_RenderButtons` y `DrawAffineTriangle` (C compilado con muchas llamadas `bl`); añadir `bl`/`blx` y saltos por tabla al traductor; medir un fotograma con tráfico; y repetir la validación en más niveles y con más llamadas.

---

## Anexo H — Motor nativo `payback_host`: el juego corre sin Unicorn, con audio, entrada y puente a Android

### H.1 Qué es

Una biblioteca en C (`payback_host/`) que ejecuta el binario original con tus datos del IPA: un **intérprete de ARMv6** (`armcore.c`: datos, memoria, multiplicaciones, saltos, extensiones de ARMv6 y VFP de simple y doble precisión), la **simulación de las 69 importaciones** del sistema (`hle.c`) y las rutinas traducidas por `arm2c.py` (opcionales). Su API (`engine.h`) avanza el juego un fotograma cada vez y admite toques, acelerómetro y audio. Sin dependencias salvo libm; sin JIT, por lo que sirve también en iOS.

### H.2 Prueba de corrección frente a Unicorn

Mismo recorrido (calibración → perfil → menú → Story → nivel 1, 400 fotogramas, toques simulados), mismos ajustes, ejecutado en el motor nativo y en la referencia de Unicorn (`payback_tools/ref_run.py`):

| Comprobación | Resultado |
|---|---|
| Llamadas al sistema (nombre, r0–r3, `sp`, `lr`) | **1.541.913 idénticas** (también en modo con rutinas traducidas) |
| Fotogramas 100, 150, 200, 280, 330 y 400 (153.600 px cada uno) | **idénticos píxel a píxel**, en los dos modos |
| Tras refactorizar a biblioteca | misma prueba repetida: idéntica |

Límites: es un solo recorrido y un solo nivel; la referencia comparte con el motor la simulación del sistema (si ambas simularan mal una importación del mismo modo, la prueba no lo vería); no se ha comparado en más niveles, ni con tráfico, ni con vídeo/música.

### H.3 Rendimiento medido (sandbox x86-64, un hilo, `gcc -O2`)

| Dato | Unicorn (referencia) | Motor nativo, solo intérprete | Motor nativo + 3 rutinas traducidas |
|---|---|---|---|
| Recorrido de 400 fotogramas con carga de nivel | 77,8 s | 9,0 s | 7,0 s |
| Fotograma de partida (380–460) | ≈ 110 ms | **24,5 ms** (3,81 M instr., 155 MIPS) | **10,7 ms** (1,53 M instr. interpretadas) |

A 30 fps hay 33,3 ms por fotograma. Aritmética sobre lo medido: sin rutinas traducidas hacen falta **≈ 114 MIPS** de intérprete (3,81 M × 30) y con ellas **≈ 46 MIPS** (1,53 M × 30). El intérprete corre aquí a ~150 MIPS; **no he medido ningún móvil**, así que no sé si cumple. Fotogramas con coches, enemigos y policía siguen sin medir.

### H.4 Audio, acelerómetro y entrada

- **Audio:** el juego registra su callback de mezcla en `Apple_InitAudio`, que llama el delegado de la app y no `OrigMain`; el motor la invoca al arrancar (`enable_audio`). `engine_audio_render` ejecuta el callback real y devuelve 44.100 Hz estéreo de 16 bits. En la prueba salen efectos en los segundos 3, 5, 8, 9 y 10, que coinciden con los cinco toques de botón (fotogramas 100, 170, 240, 275 y 310 a 30 fps). Música y vídeo siguen desactivados.
- **Acelerómetro:** se ejecuta la propia función del delegado (`accelerometer:didAccelerate:`), haciendo que `objc_msgSend` devuelva x, y, z según el selector. Con la entrada (0,5; −0,25; −0,8) las variables del juego quedan en (−0,5; 0,25; −0,8), como predecía el desensamblado (invierte x e y).
- **Toques:** `engine_touch` rellena las variables que escribe `touchesBegan`. Solo se ha verificado un dedo.

### H.5 Puente a Android (sin probar en dispositivo)

`payback_host/android/` incluye el proyecto Gradle + NDK, el puente JNI y `MainActivity.java` (importa el IPA del usuario a su carpeta privada, hilo del juego a 30 Hz con cola de eventos, escalado con bandas, acelerómetro y `AudioTrack`). **Verificado en PC:** el JNI compila con `jni.h` real y exporta sus 7 funciones, y una clase Java de prueba que lo usa ejecuta 400 fotogramas en 8,9 s con las mismas 57.190 muestras de audio no nulas que la línea de órdenes. **No verificado:** compilación con el NDK y Android Studio, que `mmap` de 1 GiB sea aceptado en un móvil, el rendimiento real, el multitoque y el mapeo de signos del acelerómetro (hipótesis anotada en el código).

### H.6 Calibración

La ruta A, que mis estimaciones anteriores situaban en ~80–85 %, ya existe como motor nativo y juega con audio. **Subo a ~90 % la probabilidad de llegar a un port jugable en Android** (estimación mía). Lo que más puede hacerla bajar es el rendimiento del intérprete en un móvil real y el comportamiento con tráfico y combate. Para iOS el intérprete no necesita JIT, pero falta el proyecto de Xcode.

### H.7 Pendiente

Compilar y probar en un Android real; medir un fotograma de partida con tráfico; ejecutar los hilos de música y vídeo (`AMA_Stream`, `AMV_Stream`); verificar multitoque; guardados y ciclo de vida (pausa/reanudación); traducir más rutinas ensamblador (`TmapFullClip`, `FlatGenlock`, `GenlockFullNoClip`, `GroundAlphaDark`…) para ganar margen; y un proyecto de Xcode.
