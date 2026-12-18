#!/usr/bin/env bash
# Erzeugt EIN komplettes Flash-Image (ab Adresse 0x0) aus Bootloader, Partitionstabelle,
# OTA-Daten, App und - falls vorhanden - der Factory-Partition (0x3E0000).
# Aufruf in WSL:  ./scripts/make_image.sh [factory-uuid]     (ohne UUID: neueste Factory-Partition)
# Ergebnis: out/rgbw_controller_full_<uuid>.bin   (ohne Factory: out/rgbw_controller_full.bin)
set -e
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OUT="$HERE/../out"
PY="$HOME/.espressif/python_env/idf5.5_py3.12_env/bin/python"
FAC_BASE="$HERE/../factory/fff2_8001"
UUID="${1:-}"
if [ -z "$UUID" ] && [ -d "$FAC_BASE" ]; then
    UUID="$(ls -t "$FAC_BASE" | while read -r d; do [ -f "$FAC_BASE/$d/$d-partition.bin" ] && echo "$d" && break; done)"
fi
ARGS=(0x0 "$OUT/bootloader.bin" 0xc000 "$OUT/partition-table.bin" 0x1d000 "$OUT/ota_data_initial.bin" 0x20000 "$OUT/rgbw_controller.bin")
NAME="rgbw_controller_full"
if [ -n "$UUID" ] && [ -f "$FAC_BASE/$UUID/$UUID-partition.bin" ]; then
    ARGS+=(0x3E0000 "$FAC_BASE/$UUID/$UUID-partition.bin")
    NAME="rgbw_controller_full_$UUID"
    echo "Factory-Partition: $UUID"
else
    echo "Keine Factory-Partition gefunden -> Image ohne Factory-Daten (Geraet startet nicht mit Factory-Provider!)"
fi
"$PY" -m esptool --chip esp32h2 merge_bin -o "$OUT/$NAME.bin" \
    --flash_mode dio --flash_size 4MB --flash_freq 48m --fill-flash-size 4MB "${ARGS[@]}"
ls -l "$OUT/$NAME.bin"
echo "Flashen (Windows):  python -m esptool --chip esp32h2 -p COMx write_flash 0x0 $NAME.bin"
