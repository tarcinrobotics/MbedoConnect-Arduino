# MbedoConnect Arduino Library

Official lightweight C++ SDK for **Mbedo Connect** (`ESP32`, `ESP8266`, and `Arduino UNO R4 WiFi`).

- Encapsulates ingestion endpoints (`https://connect.mbedo.in/api/v1/telemetry`), TLS Root CAs, auth headers, and `ArduinoJson` formatting with persistent **HTTP/TLS Keep-Alive** on ESP32 & ESP8266.
- Supports **Zero-Secret ESP32 NVS Flash (`<Preferences.h>`)** provisioning via **WebSerial** (`MBEDO_PROVISION:{...}`).
- Receives live **Spaces & 2.5D SCADA** toggles (`Mbedo.onCommand(...)`) over **HTTPS**, **WebSockets (`wss://`)**, or **MQTT / MQTTS (`3.1.1`)** via swappable `IMbedoTransport` backends.
- Built-in zero-dependency **Modbus RTU (RS-485)** and **Modbus TCP (Port 502)** adapters (`<MbedoModbus.h>`) bridge industrial PLCs, VFDs, and energy meters directly to Mbedo Connect.

---

## Supported Boards & Feature Matrix

`MbedoConnect` targets three Arduino architectures (`esp32`, `esp8266`, `renesas_uno`):

| Board Family | Arduino Core / FQBN | PlatformIO Target | Notes |
| :--- | :--- | :--- | :--- |
| **ESP32** (DevKit, S2, S3, C3, C6) | `esp32:esp32:esp32` | `espressif32` / `esp32dev` | Full feature set including NVS Preferences, TWAI CAN, ESP-NOW, OTA & Captive Portal |
| **ESP8266** (NodeMCU v2/v3, D1 Mini) | `esp8266:esp8266:nodemcuv2` | `espressif8266` / `nodemcuv2` | BearSSL TLS + `MBEDO_LOW_MEMORY` auto-scaling |
| **Arduino UNO R4 WiFi** | `arduino:renesas_uno:unor4wifi` | `renesas-ra` / `uno_r4_wifi` | `WiFiS3` / `WiFiSSLClient` + `Arduino_CAN` + `MBEDO_LOW_MEMORY` auto-scaling |

| Feature / Module | ESP32 | ESP8266 | UNO R4 WiFi |
| :--- | :---: | :---: | :---: |
| HTTPS Keep-Alive Telemetry & Commands (`MbedoConnect.h`) | Yes | Yes | Yes |
| WebSocket `wss://` / `ws://` (`MbedoWsTransport.h`) | Yes | Yes | Yes |
| MQTT 3.1.1 / MQTTS + LWT (`MbedoMqttTransport.h`) | Yes | Yes | Yes |
| Modbus RTU & TCP (`MbedoModbus.h`) | Yes | Yes | Yes |
| Offline Ring Buffer & Command ACK | Yes | Yes | Yes |
| HTTPS OTA Updates (`MbedoOta.h`) | Yes | Yes | — |
| SoftAP Captive Portal (`MbedoCaptivePortal.h`) | Yes | Yes | — |
| ESP-NOW Mesh Gateway (`MbedoEspNow.h`) | Yes | Yes | — |
| CAN / TWAI Bus Bridge (`MbedoCan.h`) | Yes | — | Yes |
| NVS Flash & WebSerial Provisioning (`Preferences.h`) | Yes | — | — |

---

## Installing in Arduino IDE / PlatformIO

### 1. Zip Import (Immediate)
1. Download the `.zip` archive from GitHub:
   `https://github.com/tarcinrobotics/MbedoConnect-Arduino/archive/refs/heads/main.zip` (or pick a tagged release `.zip` under **Releases**).
2. Install **`ArduinoJson`** from *Arduino IDE → Library Manager*.
3. Open *Sketch → Include Library → Add .ZIP Library...* and pick the downloaded file.

### 2. PlatformIO (`platformio.ini`)
```ini
lib_deps =
  bblanchon/ArduinoJson@^7
  https://github.com/tarcinrobotics/MbedoConnect-Arduino.git#v1.4.4
```

### 3. Note on Arduino IDE "Preferences"
- *File → Preferences → Additional Boards Manager URLs* installs **hardware board cores** (ESP32, VEGA ARIES).
- Libraries install through **Library Manager**, **Add .ZIP Library**, or `arduino-cli lib install --git-url https://github.com/tarcinrobotics/MbedoConnect-Arduino.git#v1.4.4` (with `library.enable_unsafe_install: true`).
- Inside ESP32 code, `<Preferences.h>` (NVS flash) stores your Wi-Fi password and device `client_secret` securely on-chip so zero secrets live in `.ino` files.

---

## Multi-Protocol Transports & Modbus Gateways

`MbedoConnect` keeps `ArduinoJson` as its **only** external dependency while letting you opt in to faster transports and industrial fieldbuses cleanly:

### 1. Swappable Northbound Transports (`IMbedoTransport`)
- **HTTPS + Keep-Alive (Default)**: Reuses TLS/TCP sockets on ESP32 & ESP8266 (`Mbedo.setKeepAlive(true)`).
- **WebSocket Push (`#include <MbedoWsTransport.h>`)**: Full-duplex `ws://` / `wss://` on port 443 with sub-50 ms command push (`Mbedo.setTransport(&ws)`).
- **MQTT 3.1.1 / MQTTS (`#include <MbedoMqttTransport.h>`)**: QoS 1 publish/subscribe, keep-alive, and retained `"online"` / `"offline"` LWT status (`Mbedo.setTransport(&mqtt)`).

```cpp
#include <MbedoConnect.h>
#include <MbedoWsTransport.h>

MbedoWsTransport ws("wss://connect.mbedo.in/api/v1/ws");

void setup() {
  Mbedo.setTransport(&ws);
  Mbedo.begin("my_device", "my_secret", "WiFi_SSID", "WiFi_PASS");
}
```

### 2. Modbus RTU & Modbus TCP (`#include <MbedoModbus.h>`)
Poll coils, discrete inputs, 16/32-bit integers, and IEEE-754 floats into `Mbedo.send()`, and bind Spaces/Control Deck commands straight to Modbus coil/register writes:

```cpp
#include <MbedoConnect.h>
#include <MbedoModbus.h>

MbedoModbusRTU modbus(Serial2, /*deRePin=*/4);

void setup() {
  Serial2.begin(9600, SERIAL_8N1, 16, 17);
  modbus.mapInputFloat(1, 0x0000, "voltage_v");
  modbus.bindCoilCommand(1, 0x0001, "pump1");
  Mbedo.addAdapter(&modbus);
  Mbedo.beginFromPreferences();
}
```

### 3. Edge Mesh, CAN Bus & Offline Reliability
- **Offline Ring Buffer**: `Mbedo.setOfflineBuffer(true)` queues unsent telemetry snapshots during Wi-Fi/WAN drops and flushes automatically on reconnect.
- **Command ACKs**: `Mbedo.setAutoAck(true)` / `Mbedo.sendAck(requestId, true)` reports execution receipts back to Mbedo Connect.
- **ESP-NOW Mesh Gateway (`#include <MbedoEspNow.h>`)**: Bridges ESP32/ESP8266 ESP-NOW sensor nodes and command routes cleanly to the cloud.
- **CAN / TWAI Bus (`#include <MbedoCan.h>`)**: Native ESP32 TWAI and Arduino UNO R4 CAN frame decoding & command transmission.
- **HTTPS OTA Updates (`#include <MbedoOta.h>`)**: TLS-verified firmware flashing from `"ota_update"` commands or `ota.updateFromUrl(...)` on ESP32 & ESP8266.
- **Wi-Fi Captive Portal (`#include <MbedoCaptivePortal.h>`)**: SoftAP setup portal (`192.168.4.1`) with Wi-Fi scan & NVS save fallback on ESP32 & ESP8266.

### Examples Included
- `01_QuickStart_HTTPS` — Minimal HTTPS telemetry sketch
- `02_ZeroSecret_Preferences_Provision` — ESP32 NVS Flash provisioning via WebSerial
- `03_Spaces_Appliance_Control` — Control Deck & Spaces 2.5D SCADA handlers
- `04_Modbus_RTU_Gateway` — RS-485 Modbus RTU meter/PLC gateway
- `05_Modbus_TCP_Bridge` — LAN Modbus TCP PLC/inverter bridge
- `06_WebSocket_Realtime_Control` — Persistent `wss://` real-time push & telemetry
- `07_MQTT_Telemetry_And_LWT` — MQTT 3.1.1 / MQTTS QoS 1 + LWT presence
- `08_EspNow_Mesh_Gateway` — ESP-NOW multi-node mesh gateway + offline ring buffer
- `09_CAN_Bus_Telemetry_Bridge` — ESP32 TWAI & UNO R4 CAN bus telemetry/command bridge
- `10_HTTPS_OTA_And_CaptivePortal` — SoftAP Wi-Fi captive portal + HTTPS OTA updates

---

## Local Compilation (Zero Cloud Minutes)

All sketch compilation verification runs locally using Arduino IDE's bundled `arduino-cli` (or `arduino-cli` in `PATH`) with persistent build caching and parallel per-board jobs, or via PlatformIO (`platformio.ini`):

```powershell
# Fast smoke check (01_QuickStart_HTTPS + unified MbedoSmokeTest across all boards in parallel):
powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1

# Full regression compile across all 25 example/board combinations:
powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1 -Suite full

# Target a specific board or auto-install missing cores + ArduinoJson:
powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1 -Board esp32
powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1 -InstallMissing

# Or compile with PlatformIO CLI (if installed):
pio run
```

On macOS/Linux:

```bash
bash extras/compile-local.sh all smoke
```

---

## Publishing Updates & Releases (Self-Managed)

Use `extras/release.ps1` to validate Arduino Library Manager compliance, compile all examples locally, bump the version in `library.properties` & `README.md`, commit, create tag `vX.Y.Z`, and push `origin main --tags`:

```powershell
# Compliance check + local compilation only (no git/version mutations):
powershell -ExecutionPolicy Bypass -File extras/release.ps1 -CheckOnly

# Preview a patch release without modifying files or pushing:
powershell -ExecutionPolicy Bypass -File extras/release.ps1 -Bump patch -DryRun

# Bump patch version, compile, commit, tag vX.Y.Z, and push origin main --tags:
powershell -ExecutionPolicy Bypass -File extras/release.ps1 -Bump patch

# Or release an explicit version:
powershell -ExecutionPolicy Bypass -File extras/release.ps1 -Version 1.2.0
```

Once tagged on GitHub, submit a PR adding `https://github.com/tarcinrobotics/MbedoConnect-Arduino` to [`arduino/library-registry`](https://github.com/arduino/library-registry) (`repositories.txt`) so developers can install **`MbedoConnect`** directly in Arduino Library Manager.
