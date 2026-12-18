#!/usr/bin/env bash
# Build the firmware in WSL. Build directory lives in the WSL filesystem (fast), output is copied to ../out
set -e
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$HERE/env.sh"
BUILD_DIR="$HOME/esp/build/rgbw_controller"
cd "$HERE/../rgbw_controller"
[ -f sdkconfig.defaults ] || "$HERE/gen_sdkconfig.sh"
if [ ! -f "$BUILD_DIR/.configured" ]; then
    idf.py -B "$BUILD_DIR" set-target esp32h2
    touch "$BUILD_DIR/.configured"
fi
# Matter software version (reported by the device, compared by the OTA requestor) comes from version.txt
VER="$(tr -d ' \r\n' < "$HERE/../version.txt")"
for kv in "CONFIG_DEVICE_SOFTWARE_VERSION_NUMBER=$VER" "CONFIG_DEVICE_SOFTWARE_VERSION_STRING=\"1.0.$VER\""; do
    key="${kv%%=*}"
    if grep -q "^$key=" sdkconfig 2>/dev/null; then sed -i "s|^$key=.*|$kv|" sdkconfig; else echo "$kv" >> sdkconfig; fi
done
# Test VID/PID must match the test CD (eigenes CD (selbst signiert mit dem Test-Signing-Key des SDK)) used in the factory partition
for kv in "CONFIG_DEVICE_VENDOR_ID=0xFFF2" "CONFIG_DEVICE_PRODUCT_ID=0x8302"; do
    key="${kv%%=*}"
    if grep -q "^$key=" sdkconfig 2>/dev/null; then sed -i "s|^$key=.*|$kv|" sdkconfig; else echo "$kv" >> sdkconfig; fi
done
echo "Firmware-Version: $VER (1.0.$VER)"
idf.py -B "$BUILD_DIR" "${@:-build}"
if [ "${1:-build}" = "build" ]; then
    OUT="$HERE/../out"
    mkdir -p "$OUT"
    cp "$BUILD_DIR/bootloader/bootloader.bin" "$BUILD_DIR/partition_table/partition-table.bin" \
       "$BUILD_DIR/ota_data_initial.bin" "$BUILD_DIR/rgbw_controller.bin" "$OUT/" 2>/dev/null || true
    cp "$BUILD_DIR/flasher_args.json" "$OUT/" 2>/dev/null || true
    echo "Binaries copied to $OUT"
fi
