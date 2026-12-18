#!/usr/bin/env bash
# Erzeugt ein Matter-OTA-Image (.ota) aus der aktuellen Firmware.
# Aufruf in WSL:  ./scripts/make_ota.sh [--bump]
#   --bump   erhoeht zuerst version.txt um 1 (Pflicht fuer jedes neue Update: Version muss groesser sein
#            als die auf dem Geraet laufende)
# Ergebnis: out/rgbw_controller_v<N>.ota   (VID 0xFFF2, PID 0x8001 wie in der Factory-Partition)
set -e
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$HERE/.."
VID=0xFFF2
PID=0x8001
if [ "${1:-}" = "--bump" ]; then
    echo $(( $(tr -d ' \r\n' < "$ROOT/version.txt") + 1 )) > "$ROOT/version.txt"
fi
"$HERE/build.sh"
VER="$(tr -d ' \r\n' < "$ROOT/version.txt")"
source "$HERE/env.sh" >/dev/null
TOOL="$ESP_MATTER_PATH/connectedhomeip/connectedhomeip/src/app/ota_image_tool.py"
PY="$HOME/.espressif/python_env/idf5.5_py3.12_env/bin/python"
OUT="$ROOT/out/rgbw_controller_v$VER.ota"
rm -f "$OUT"
"$PY" "$TOOL" create -v "$VID" -p "$PID" -vn "$VER" -vs "1.0.$VER" -da sha256 \
    "$ROOT/out/rgbw_controller.bin" "$OUT"
"$PY" "$TOOL" show "$OUT" | head -12
ls -l "$OUT"
echo "Fertig. Version $VER (1.0.$VER). Dieses .ota-Image dem OTA-Provider geben."
