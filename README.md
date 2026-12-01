# MbedoConnect Arduino Library

Official lightweight C++ SDK for **Mbedo Connect** (`ESP32`, `ESP8266`, and `Arduino UNO R4 WiFi`).

- Encapsulates ingestion endpoints (`https://connect.mbedo.in/api/v1/telemetry`), TLS Root CAs, auth headers, and `ArduinoJson` formatting.
- Supports **Zero-Secret ESP32 NVS Flash (`<Preferences.h>`)** provisioning via **WebSerial** (`MBEDO_PROVISION:{...}`).
- Receives live **Spaces & 2.5D SCADA** toggles (`Mbedo.onCommand(...)`) even over HTTPS-only networks where MQTT ports are firewalled.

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
  https://github.com/tarcinrobotics/MbedoConnect-Arduino.git#v1.1.0
```

### 3. Note on Arduino IDE "Preferences"
- *File → Preferences → Additional Boards Manager URLs* installs **hardware board cores** (ESP32, VEGA ARIES).
- Libraries install through **Library Manager**, **Add .ZIP Library**, or `arduino-cli lib install --git-url https://github.com/tarcinrobotics/MbedoConnect-Arduino.git#v1.1.0` (with `library.enable_unsafe_install: true`).
- Inside ESP32 code, `<Preferences.h>` (NVS flash) stores your Wi-Fi password and device `client_secret` securely on-chip so zero secrets live in `.ino` files.

---

## Local Compilation (Zero Cloud Minutes)

All sketch compilation verification runs locally using Arduino IDE's bundled `arduino-cli`:

```powershell
# From mbedo-connect root:
pnpm arduino:compile

# Or target a specific board / auto-install missing cores + ArduinoJson:
powershell -ExecutionPolicy Bypass -File packages/arduino-mbedo-connect/extras/compile-local.ps1 -Board esp32
pnpm arduino:setup
```

---

## Publishing Updates & Releases (Self-Managed)

From the root of `mbedo-connect`, verify locally and push to `tarcinrobotics/MbedoConnect-Arduino` cleanly:

```powershell
# Compile-verify + subtree-split push to main
pnpm arduino:publish

# Also create & push the vX.Y.Z tag from library.properties
powershell -ExecutionPolicy Bypass -File scripts/publish-arduino-lib.ps1 -Tag
```

From the root of `mbedo-connect`:

```bash
git subtree split --prefix=packages/arduino-mbedo-connect -b mbedo-arduino-lib
git push --force https://github.com/tarcinrobotics/MbedoConnect-Arduino.git mbedo-arduino-lib:main
git tag v1.1.0 mbedo-arduino-lib
git push https://github.com/tarcinrobotics/MbedoConnect-Arduino.git v1.1.0
```

Then submit a PR adding `https://github.com/tarcinrobotics/MbedoConnect-Arduino` to [`arduino/library-registry`](https://github.com/arduino/library-registry) so developers can install **`MbedoConnect`** directly in Arduino Library Manager!
