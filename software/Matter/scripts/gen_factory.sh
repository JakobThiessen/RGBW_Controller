#!/usr/bin/env bash
# Erzeugt Factory-Partitionen (eigener Passcode + Discriminator, DAC, QR-Code) fuer N Geraete.
# Aufruf in WSL:  ./scripts/gen_factory.sh [Anzahl]
# Ausgabe: software/Matter/factory/fff1_8000/<uuid>/  (<uuid>-partition.bin, -qrcode.png, -onb_codes.csv)
# ACHTUNG: Der Ordner enthaelt private Schluessel und Passcodes -> nicht committen (.gitignore).
# Es werden die Test-PAI/-CD des Matter-SDK (VID 0xFFF1 / PID 0x8000) benutzt (keine Zertifizierung).
set -e
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
COUNT="${1:-1}"
PY="$HOME/.espressif/python_env/idf5.5_py3.12_env/bin"
ATT="${ESP_MATTER_PATH:-$HOME/esp/esp-matter}/connectedhomeip/connectedhomeip/credentials/test/attestation"
"$PY/pip" show esp-matter-mfg-tool >/dev/null 2>&1 || "$PY/python" -m pip install esp-matter-mfg-tool
"$PY/esp-matter-mfg-tool" -n "$COUNT" --target esp32h2 \
    -v 0xFFF1 -p 0x8000 --vendor-name "RGBW" --product-name "RGBW Controller" \
    --pai -c "$ATT/Chip-Test-PAI-FFF1-8000-Cert.pem" -k "$ATT/Chip-Test-PAI-FFF1-8000-Key.pem" \
    -cd "$HERE/../rgbw_controller/main/certification_declaration/certification_declaration.der" \
    --outdir "$HERE/../factory"
echo
echo "Onboarding-Codes (qrcode,manualcode,discriminator,passcode):"
cat "$HERE"/../factory/fff1_8000/*/*-onb_codes.csv | grep -v '^qrcode'
