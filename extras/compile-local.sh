#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
LIBRARY_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
CACHE_ROOT="${TMPDIR:-/tmp}/mbedoconnect-build-cache"

if ! command -v arduino-cli >/dev/null 2>&1; then
  echo "arduino-cli not found in PATH." >&2
  exit 1
fi

BOARD="${1:-all}"
SUITE="${2:-smoke}"
CORES_JSON="$(arduino-cli core list --format json)"

compile_target() {
  local key="$1"
  local fqbn="$2"
  shift 2
  for sketch in "$@"; do
    local name
    name="$(basename "$sketch")"
    local build_path="$CACHE_ROOT/$key/$name"
    mkdir -p "$build_path"
    echo "[COMPILE] $fqbn -> $sketch"
    local target_fqbn="$fqbn"
    if [[ "$key" == "esp32" && "$sketch" == "examples/14_BLE_Provisioning" ]]; then
      target_fqbn="esp32:esp32:esp32:PartitionScheme=huge_app"
    fi
    arduino-cli compile --fqbn "$target_fqbn" --library "$LIBRARY_ROOT" --build-path "$build_path" --jobs 0 "$LIBRARY_ROOT/$sketch"
  done
}

compiled=0

if [[ "$BOARD" == "all" || "$BOARD" == "esp32" ]] && echo "$CORES_JSON" | grep -q "esp32:esp32"; then
  if [[ "$SUITE" == "smoke" ]]; then
    compile_target "esp32" "esp32:esp32:esp32" \
      "examples/01_QuickStart_HTTPS" \
      "extras/smoke/MbedoSmokeTest"
    compiled=$((compiled + 2))
  else
    compile_target "esp32" "esp32:esp32:esp32" \
      "examples/01_QuickStart_HTTPS" \
      "examples/02_ZeroSecret_Preferences_Provision" \
      "examples/03_Spaces_Appliance_Control" \
      "examples/04_Modbus_RTU_Gateway" \
      "examples/05_Modbus_TCP_Bridge" \
      "examples/06_WebSocket_Realtime_Control" \
      "examples/07_MQTT_Telemetry_And_LWT" \
      "examples/08_EspNow_Mesh_Gateway" \
      "examples/09_CAN_Bus_Telemetry_Bridge" \
      "examples/10_HTTPS_OTA_And_CaptivePortal" \
      "examples/12_USB_Serial_Bridge" \
      "examples/13_CoAP_Edge_Telemetry" \
      "examples/14_BLE_Provisioning" \
      "examples/15_LoRa_Gateway_And_Node"
    compiled=$((compiled + 14))
  fi
fi

if [[ "$BOARD" == "all" || "$BOARD" == "esp8266" ]] && echo "$CORES_JSON" | grep -q "esp8266:esp8266"; then
  if [[ "$SUITE" == "smoke" ]]; then
    compile_target "esp8266" "esp8266:esp8266:nodemcuv2" \
      "examples/01_QuickStart_HTTPS" \
      "extras/smoke/MbedoSmokeTest"
    compiled=$((compiled + 2))
  else
    compile_target "esp8266" "esp8266:esp8266:nodemcuv2" \
      "examples/01_QuickStart_HTTPS" \
      "examples/03_Spaces_Appliance_Control" \
      "examples/04_Modbus_RTU_Gateway" \
      "examples/05_Modbus_TCP_Bridge" \
      "examples/06_WebSocket_Realtime_Control" \
      "examples/07_MQTT_Telemetry_And_LWT" \
      "examples/08_EspNow_Mesh_Gateway" \
      "examples/10_HTTPS_OTA_And_CaptivePortal"
    compiled=$((compiled + 8))
  fi
fi

if [[ "$BOARD" == "all" || "$BOARD" == "r4" ]] && echo "$CORES_JSON" | grep -q "arduino:renesas_uno"; then
  if [[ "$SUITE" == "smoke" ]]; then
    compile_target "r4" "arduino:renesas_uno:unor4wifi" \
      "examples/01_QuickStart_HTTPS" \
      "extras/smoke/MbedoSmokeTest"
    compiled=$((compiled + 2))
  else
    compile_target "r4" "arduino:renesas_uno:unor4wifi" \
      "examples/01_QuickStart_HTTPS" \
      "examples/03_Spaces_Appliance_Control" \
      "examples/04_Modbus_RTU_Gateway" \
      "examples/05_Modbus_TCP_Bridge" \
      "examples/06_WebSocket_Realtime_Control" \
      "examples/07_MQTT_Telemetry_And_LWT" \
      "examples/09_CAN_Bus_Telemetry_Bridge" \
      "examples/12_USB_Serial_Bridge"
    compiled=$((compiled + 8))
  fi
fi

if [[ "$BOARD" == "all" || "$BOARD" == "avr" ]] && echo "$CORES_JSON" | grep -q "arduino:avr"; then
  compile_target "avr" "arduino:avr:mega" "examples/12_USB_Serial_Bridge"
  compiled=$((compiled + 1))
fi

if [[ "$BOARD" == "all" || "$BOARD" == "rp2040" ]] && echo "$CORES_JSON" | grep -q "rp2040:rp2040"; then
  if [[ "$SUITE" == "smoke" ]]; then
    compile_target "rp2040" "rp2040:rp2040:rpipicow" \
      "examples/01_QuickStart_HTTPS" \
      "extras/smoke/MbedoSmokeTest"
    compiled=$((compiled + 2))
  else
    compile_target "rp2040" "rp2040:rp2040:rpipicow" \
      "examples/01_QuickStart_HTTPS" \
      "examples/03_Spaces_Appliance_Control" \
      "examples/04_Modbus_RTU_Gateway" \
      "examples/05_Modbus_TCP_Bridge" \
      "examples/06_WebSocket_Realtime_Control" \
      "examples/07_MQTT_Telemetry_And_LWT" \
      "examples/12_USB_Serial_Bridge"
    compiled=$((compiled + 7))
  fi
fi

if [[ "$BOARD" == "all" || "$BOARD" == "samd" ]] && echo "$CORES_JSON" | grep -q "arduino:samd"; then
  compile_target "samd" "arduino:samd:nano_33_iot" "examples/12_USB_Serial_Bridge"
  compiled=$((compiled + 1))
fi

if [[ "$BOARD" == "all" || "$BOARD" == "stm32" ]] && echo "$CORES_JSON" | grep -q "STMicroelectronics:stm32"; then
  compile_target "stm32" "STMicroelectronics:stm32:GenF4:pnum=BLACKPILL_F411CE" "examples/12_USB_Serial_Bridge"
  compiled=$((compiled + 1))
fi

echo "Local verification summary: $compiled compiled."
if [[ "$compiled" -eq 0 ]]; then
  echo "No matching board cores installed locally." >&2
  exit 1
fi
