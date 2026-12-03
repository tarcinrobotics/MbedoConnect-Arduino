# MbedoConnect Arduino Library

Official lightweight C++ SDK for **Mbedo Connect** (`ESP32`, `ESP8266`, `Arduino UNO R4 WiFi/Minima`, `Raspberry Pi Pico W`, `Nano 33 IoT / MKR WiFi 1010`, `VEGA ARIES IoT v2.0 / v3.0`, `STM32`, and `AVR Uno/Mega`).

- Encapsulates ingestion endpoints (`https://connect.mbedo.in/api/v1/telemetry`), TLS Root CAs, auth headers, and `ArduinoJson` formatting with persistent **HTTP/TLS Keep-Alive** on ESP32 & ESP8266.
- Supports **Zero-Secret ESP32 NVS Flash (`<Preferences.h>`)** provisioning via **WebSerial** (`MBEDO_PROVISION:{...}`), plus **`MbedoSerialTransport`** for zero-Wi-Fi USB-C / UART JSON telemetry bridges.
- Receives live **Spaces & 2.5D SCADA** toggles (`Mbedo.onCommand(...)`) over **HTTPS**, **WebSockets (`wss://`)**, **MQTT / MQTTS (`3.1.1`)**, or **USB Serial**, and accepts any Arduino **`Client*`** (`EthernetClient` W5100/W5500, GSM/LTE, WiFiEspAT) via `Mbedo.setClient(&client)`.
- Built-in zero-dependency **Modbus RTU (RS-485)** and **Modbus TCP (Port 502)** adapters (`<MbedoModbus.h>`) bridge industrial PLCs, VFDs, and energy meters directly to Mbedo Connect.

---

## Supported Boards & Feature Matrix

`MbedoConnect` compiles cleanly across Wi-Fi MCUs, wired W5100/W5500 Ethernet boards, VEGA ARIES boards, and non-Wi-Fi serial MCUs (`architectures=*`):

| Board Family | Arduino Core / FQBN | Transport Stack | Notes |
| :--- | :--- | :--- | :--- |
| **ESP32** (DevKit, S2, S3, C3, C6, Nano ESP32) | `esp32:esp32:esp32` | `WiFiClientSecure` + `HTTPClient` | Full feature set including NVS Preferences, TWAI CAN, ESP-NOW, OTA & Captive Portal |
| **ESP8266** (NodeMCU v2/v3, D1 Mini) | `esp8266:esp8266:nodemcuv2` | BearSSL + `ESP8266HTTPClient` | BearSSL TLS + `MBEDO_LOW_MEMORY` auto-scaling |
| **Arduino UNO R4 WiFi / Minima** | `arduino:renesas_uno:unor4wifi` | `WiFiS3` / `WiFiSSLClient` / Serial | `Arduino_CAN` + `MBEDO_LOW_MEMORY`; Minima uses `MbedoSerialTransport` or W5500 `EthernetClient` |
| **Raspberry Pi Pico W / Pico 2 W** | `rp2040:rp2040:rpipicow` | BearSSL + `HTTPClient` | Full HTTPS, WebSocket (`wss://`), MQTT/MQTTS, and Modbus support via `arduino-pico` |
| **Nano 33 IoT / MKR WiFi 1010 / UNO WiFi Rev2** | `arduino:samd:nano_33_iot` | `WiFiNINA` + `WiFiSSLClient` | Hardware ECC608 TLS via `WiFiSSLClient` + `MBEDO_LOW_MEMORY` |
| **Arduino GIGA R1 WiFi / Portenta H7** | `arduino:mbed_giga:giga` | `WiFi` + `WiFiSSLClient` | Dual-core STM32H7 Wi-Fi + TLS |
| **VEGA ARIES IoT v2.0 / v3.0** | `vega:riscv` (`THEJAS32`) | `VEGA_WiFiNINA` / `WiFiEspAT` / W5500 / USB-C | Native onboard Wi-Fi (`v2.0`), ESP-AT / W5500 / USB Serial (`v3.0`) |
| **STM32 & AVR (Uno / Mega 2560)** | `arduino:avr:mega`, `STMicroelectronics:stm32:*` | W5100/W5500 `EthernetClient` or USB Serial | Plug-in `Mbedo.setClient(&eth)` or `#define MBEDO_NO_WIFI 1` + `MbedoSerialTransport` |

| Feature / Module | ESP32 | ESP8266 | Pico W | R4 / Nano 33 IoT / ARIES | STM32 / AVR |
| :--- | :---: | :---: | :---: | :---: | :---: |
| HTTPS / HTTP Telemetry & Commands (`MbedoConnect.h`) | Yes | Yes | Yes | Yes | EthernetClient |
| WebSocket `wss://` / `ws://` (`MbedoWsTransport.h`) | Yes | Yes | Yes | Yes | EthernetClient |
| MQTT 3.1.1 / MQTTS + LWT (`MbedoMqttTransport.h`) | Yes | Yes | Yes | Yes | EthernetClient |
| CoAP / UDP Edge (`MbedoCoapTransport.h`) | Yes | Yes | Yes | Yes | EthernetUDP |
| USB-C / UART WebSerial Bridge (`MbedoSerialTransport.h`) | Yes | Yes | Yes | Yes | Yes |
| Modbus RTU & TCP (`MbedoModbus.h`) | Yes | Yes | Yes | Yes | Yes (Custom Client) |
| LoRa / LoRaWAN Gateway & Node (`MbedoLora.h`) | Yes | Yes | Yes | Yes | Yes |
| Offline Ring Buffer & Command ACK | Yes | Yes | Yes | Yes | Scaled |
| HTTPS OTA Updates (`MbedoOta.h`) | Yes | Yes | — | — | — |
| SoftAP Captive Portal (`MbedoCaptivePortal.h`) | Yes | Yes | — | — | — |
| BLE GATT Provisioning (`MbedoBleProvisioning.h`) | Yes | — | — | ArduinoBLE | — |
| ESP-NOW Mesh Gateway (`MbedoEspNow.h`) | Yes | Yes | — | — | — |
| CAN / TWAI Bus Bridge (`MbedoCan.h`) | Yes | — | — | R4 | — |
| NVS Flash & WebSerial Provisioning (`Preferences.h`) | Yes | — | — | — | — |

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
  https://github.com/tarcinrobotics/MbedoConnect-Arduino.git#v1.6.3
```

### 3. Note on Arduino IDE "Preferences"
- *File → Preferences → Additional Boards Manager URLs* installs **hardware board cores** (ESP32, VEGA ARIES).
- Libraries install through **Library Manager**, **Add .ZIP Library**, or `arduino-cli lib install --git-url https://github.com/tarcinrobotics/MbedoConnect-Arduino.git#v1.6.3` (with `library.enable_unsafe_install: true`).
- Inside ESP32 code, `<Preferences.h>` (NVS flash) stores your Wi-Fi password and device `client_secret` securely on-chip so zero secrets live in `.ino` files.

---

## Multi-Protocol Transports & Modbus Gateways

`MbedoConnect` keeps `ArduinoJson` as its **only** external dependency while letting you opt in to faster transports and industrial fieldbuses cleanly:

### 1. Swappable Northbound Transports (`IMbedoTransport`)
- **HTTPS + Keep-Alive (Default)**: Reuses TLS/TCP sockets on ESP32 & ESP8266 (`Mbedo.setKeepAlive(true)`).
- **WebSocket Push (`#include <MbedoWsTransport.h>`)**: Full-duplex `ws://` / `wss://` on port 443 with sub-50 ms command push (`Mbedo.setTransport(&ws)`).
- **MQTT 3.1.1 / MQTTS (`#include <MbedoMqttTransport.h>`)**: QoS 1 publish/subscribe, keep-alive, and retained `"online"` / `"offline"` LWT status (`Mbedo.setTransport(&mqtt)`).
- **CoAP / UDP (`#include <MbedoCoapTransport.h>`)**: Lightweight RFC 7252 Confirmable/Non-Confirmable CoAP over `WiFiUDP` or `EthernetUDP` (`Mbedo.setTransport(&coap)`).
- **LoRa / LoRaWAN (`#include <MbedoLora.h>`)**: Zero-dependency AT-command LoRa (`RYLR998` / `LoRa-E5`), optional `<LoRa.h>` SPI, or RadioLib callbacks via `MbedoLoraGateway` & `MbedoLoraTransport`.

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
- **BLE GATT Provisioning (`#include <MbedoBleProvisioning.h>`)**: Zero-secret Bluetooth Low Energy Wi-Fi & device credential provisioning on ESP32 & `ArduinoBLE` boards.
- **LoRa Field Gateway & Node (`#include <MbedoLora.h>`)**: Sub-GHz telemetry aggregation with RSSI/SNR metrics and downlink command routing.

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
- `11_Ethernet_W5500_And_STM32` — Wired W5100/W5500 Ethernet via `Mbedo.setClient(&eth)` & `Mbedo.setLinkCheck(...)`
- `12_USB_Serial_Bridge` — Zero-Wi-Fi USB-C / UART WebSerial bridge via `#define MBEDO_NO_WIFI 1` & `MbedoSerialTransport`
- `13_CoAP_Edge_Telemetry` — RFC 7252 CoAP over UDP edge telemetry & commands
- `14_BLE_Provisioning` — BLE GATT Wi-Fi & NVS Flash provisioning (`MbedoBleProvisioning`)
- `15_LoRa_Gateway_And_Node` — Sub-GHz LoRa gateway & command bridge (`MbedoLoraGateway`)
- `16_LocalWebServer_And_SoftAP` — Existing LAN `WebServer` + `SoftAP` (`WIFI_AP_STA`) + mixed Active-LOW/HIGH relays with instant `stateDirty` sync

### Embedding Into an Existing Sketch
Already have a working Arduino sketch with sensors, relays, a local `WebServer`, or `SoftAP`? See [**docs/EMBEDDING_GUIDE.md**](docs/EMBEDDING_GUIDE.md) for step-by-step migration recipes, board startup rules, Active-LOW vs Active-HIGH relay handling, and troubleshooting.

### 4. Wired Ethernet, GSM, STM32 & USB Serial (Non-Wi-Fi Boards)
```cpp
#define MBEDO_NO_WIFI 1 // Omit Wi-Fi headers on Uno, Mega 2560, UNO R4 Minima, or STM32
#include <MbedoConnect.h>
#include <MbedoSerialTransport.h>

MbedoSerialTransport usbBridge(Serial);

void setup() {
  Serial.begin(115200);
  Mbedo.setTransport(&usbBridge);
  Mbedo.beginNoWiFi("my_device_id");
}
```

---

## Local Compilation (Zero Cloud Minutes)

All sketch compilation verification runs locally using Arduino IDE's bundled `arduino-cli` (or `arduino-cli` in `PATH`) with persistent build caching and parallel per-board jobs, or via PlatformIO (`platformio.ini`):

```powershell
# Fast smoke check across all installed board cores in parallel:
powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1

# Full regression compile across all supported example/board combinations:
powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1 -Suite full

# Target a specific board (esp32, esp8266, r4, avr, rp2040, samd, stm32) or auto-install missing cores:
powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1 -Board avr
powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1 -InstallMissing

# Run host-native C++ unit tests (MSVC or g++):
powershell -ExecutionPolicy Bypass -File extras/run-tests.ps1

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
