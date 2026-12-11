#!/bin/sh
# Prueba de paridad: el motor nativo debe producir exactamente las mismas llamadas al sistema y los mismos fotogramas que la referencia de Unicorn.
# Requisitos: Python con unicorn/numpy, PAYBACK_ROOT = carpeta Payback.app, y 'ii.txt' (salida de radare2 'ii') en ../../payback_tools.
set -e
ROOT=${PAYBACK_ROOT:-/tmp/ipa/Payload/Payback.app}; TOOLS=$(cd "$(dirname "$0")/../../payback_tools" && pwd); HOST=$(cd "$(dirname "$0")/.." && pwd)
TAPS='100,6,240,212;170,6,240,230;240,6,240,102;275,6,240,120;310,6,240,220'; SAVE=100,150,200,280,330,400; W=${TMPDIR:-/tmp}/parity; rm -rf "$W" /tmp/payback_docs; mkdir -p "$W"
make -C "$HOST" payback_host >/dev/null
for MODE in "" "--lift"; do
  rm -rf /tmp/payback_docs
  "$HOST/payback_host" "$ROOT" --docs /tmp/payback_docs --out "$W/nat$MODE" --frames 400 --taps "$TAPS" --save $SAVE --skip-media --trace "$W/nat$MODE.trace" $MODE 2>&1 | tail -1
done
rm -rf /tmp/payback_docs; cd "$TOOLS"
PAYBACK_ROOT=$ROOT PAYBACK_TRACE="$W/ref.trace" PAYBACK_STK=0x3f000000 python3 ref_run.py 400 "$TAPS" $SAVE 1 "$W/ref"
for MODE in "" "--lift"; do
  cmp -s "$W/nat$MODE.trace" "$W/ref.trace" && echo "trazas identicas (modo '${MODE:-interprete}')" || { echo "TRAZAS DIFIEREN (modo '${MODE:-interprete}')"; exit 1; }
  for F in 100 150 200 280 330 400; do cmp -s "$W/nat$MODE/frame_$(printf %03d $F).raw" "$W/ref/frame_$(printf %03d $F).raw" || { echo "FOTOGRAMA $F DIFIERE (modo '${MODE:-interprete}')"; exit 1; }; done
  echo "fotogramas identicos (modo '${MODE:-interprete}')"
done
