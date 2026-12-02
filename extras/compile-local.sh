#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
LIBRARY_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"

if ! command -v arduino-cli >/dev/null 2>&1; then
  echo "arduino-cli not found in PATH." >&2
  exit 1
fi

BOARD="${1:-all}"
CORES_JSON="$(arduino-cli core list --format json)"

compile_target() {
  local fqbn="$1"
  shift
  for sketch in "$@"; do
    echo "[COMPILE] $fqbn -> $sketch"
    arduino-cli compile --fqbn "$fqbn" --library "$LIBRARY_ROOT" "$LIBRARY_ROOT/$sketch"
  done
}

compiled=0

if [[ "$BOARD" == "all" || "$BOARD" == "esp32" ]] && echo "$CORES_JSON" | grep -q "esp32:esp32"; then
  compile_target "esp32:esp32:esp32" \
    "examples/01_QuickStart_HTTPS" \
    "examples/02_ZeroSecret_Preferences_Provision" \
    "examples/03_Spaces_Appliance_Control" \
    "examples/04_Modbus_RTU_Gateway" \
    "examples/05_Modbus_TCP_Bridge" \
    "examples/06_WebSocket_Realtime_Control" \
    "examples/07_MQTT_Telemetry_And_LWT" \
    "examples/08_EspNow_Mesh_Gateway" \
    "examples/09_CAN_Bus_Telemetry_Bridge"
  compiled=$((compiled + 9))
fi

if [[ "$BOARD" == "all" || "$BOARD" == "esp8266" ]] && echo "$CORES_JSON" | grep -q "esp8266:esp8266"; then
  compile_target "esp8266:esp8266:nodemcuv2" \
    "examples/01_QuickStart_HTTPS" \
    "examples/03_Spaces_Appliance_Control" \
    "examples/04_Modbus_RTU_Gateway" \
    "examples/05_Modbus_TCP_Bridge" \
    "examples/06_WebSocket_Realtime_Control" \
    "examples/07_MQTT_Telemetry_And_LWT" \
    "examples/08_EspNow_Mesh_Gateway"
  compiled=$((compiled + 7))
fi

if [[ "$BOARD" == "all" || "$BOARD" == "r4" ]] && echo "$CORES_JSON" | grep -q "arduino:renesas_uno"; then
  compile_target "arduino:renesas_uno:unor4wifi" \
    "examples/01_QuickStart_HTTPS" \
    "examples/03_Spaces_Appliance_Control" \
    "examples/04_Modbus_RTU_Gateway" \
    "examples/05_Modbus_TCP_Bridge" \
    "examples/06_WebSocket_Realtime_Control" \
    "examples/07_MQTT_Telemetry_And_LWT" \
    "examples/09_CAN_Bus_Telemetry_Bridge"
  compiled=$((compiled + 7))
fi

echo "Local verification summary: $compiled compiled."
if [[ "$compiled" -eq 0 ]]; then
  echo "No matching board cores installed locally." >&2
  exit 1
fi
