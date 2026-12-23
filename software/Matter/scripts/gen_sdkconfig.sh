#!/usr/bin/env bash
# Generates rgbw_controller/sdkconfig.defaults from the esp-matter light example
# (release/v1.5) plus the project specific settings. Run in WSL.
set -e
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
L="${ESP_MATTER_PATH:-$HOME/esp/esp-matter}/examples/light"
OUT="$HERE/../rgbw_controller/sdkconfig.defaults"
{
  echo "# RGBW Controller - ESP32-H2, Matter over Thread."
  echo "# Based on esp-matter light example (release/v1.5) + project changes (see bottom)."
  cat "$L/sdkconfig.defaults.esp32h2"
  echo
  grep -v "SUPPORT_ELECTRICAL_POWER_MEASUREMENT_CLUSTER\|SUPPORT_ELECTRICAL_ENERGY_MEASUREMENT_CLUSTER\|SUPPORT_POWER_TOPOLOGY_CLUSTER\|CHIP_SHELL\|MAX_DYNAMIC_ENDPOINT_COUNT\|^# This example only" "$L/sdkconfig.defaults"
  cat <<'EOF'

# ---- Project specific ----
# light + 2 contact sensors + electrical sensor + 2 switches (Thread role, reboot)
CONFIG_ESP_MATTER_MAX_DYNAMIC_ENDPOINT_COUNT=8
CONFIG_ENABLE_CHIP_SHELL=n
# Console / logs over the H2 native USB Serial/JTAG port
CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y
CONFIG_ESP_CONSOLE_UART_DEFAULT=n
# Needed clusters for the electrical sensor endpoint
CONFIG_SUPPORT_ELECTRICAL_POWER_MEASUREMENT_CLUSTER=y
CONFIG_SUPPORT_ELECTRICAL_ENERGY_MEASUREMENT_CLUSTER=y
CONFIG_SUPPORT_POWER_TOPOLOGY_CLUSTER=y
# Factory data (passcode, discriminator, DAC, CD) from partition "fctry" (see scripts/gen_factory.sh)
CONFIG_ENABLE_ESP32_FACTORY_DATA_PROVIDER=y
CONFIG_ENABLE_ESP32_DEVICE_INSTANCE_INFO_PROVIDER=y
CONFIG_CHIP_FACTORY_NAMESPACE_PARTITION_LABEL="fctry"
EOF
} > "$OUT"
echo "written $OUT"
