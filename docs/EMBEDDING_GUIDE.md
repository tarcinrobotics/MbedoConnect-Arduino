# Embedding MbedoConnect Into an Existing Arduino Sketch

This guide shows how to add **Mbedo Connect** telemetry and real-time **Spaces / Control Deck** command handling into an existing Arduino sketch without breaking your local Wi-Fi Access Point, `WebServer`, relay polarities, or sensor loops.

---

## 1. Golden Rules (Read First)

1. **Always initialize Serial before `Mbedo.begin*`:** call `Serial.begin(115200);` first so Wi-Fi, NTP, and TLS diagnostics appear on startup.
2. **Choose the right transport:**
   - **Actuators / Switches / SCADA (`<50 ms` push):** `#include <MbedoWsTransport.h>` with `MbedoWsTransport wsTransport("wss://connect.mbedo.in/api/v1/ws");` and `Mbedo.setTransport(&wsTransport);`.
   - **Sensors only (low overhead):** use default HTTPS Keep-Alive (no extra transport object needed).
   - **MQTT / CoAP / USB Serial:** `#include <MbedoMqttTransport.h>`, `<MbedoCoapTransport.h>`, or `<MbedoSerialTransport.h>`.
3. **Never block `loop()` with long `delay()` calls when using WebSockets:** replace `delay(5000);` with `if (Mbedo.every(5000)) { ... }` and keep `Mbedo.run();` at the top of `loop()`.
4. **Preserve `WiFi.softAP(...)` after `Mbedo.begin(...)`:** `Mbedo.begin(...)` switches Wi-Fi to `WIFI_STA`. If your sketch also runs a local SoftAP (e.g., `Home_Control` at `192.168.4.1`), call `WiFi.mode(WIFI_AP_STA);` and `WiFi.softAP(apSsid, apPassword, staChannel);` **after** `Mbedo.begin(...)`.
5. **Respect Active-LOW vs Active-HIGH relay polarity:** many 3.3V / optocoupler relay modules turn **ON** with `LOW` and **OFF** with `HIGH`, while plain LEDs turn **ON** with `HIGH`. Keep explicit per-channel polarity so Cloud commands and local routes match your hardware.
6. **Publish immediately after state changes (`stateDirty`):** set `stateDirty = true;` whenever either `[Cloud]` or `[Web]`/button changes a state, then check `if (Mbedo.isConnected() && (stateDirty || Mbedo.every(5000)))` so the Mbedo UI updates right away instead of waiting 5 seconds.

---

## 2. Board Startup Cheat Sheet

| Board | Recommended `begin` Call | Notes |
| :--- | :--- | :--- |
| **ESP32** (`DevKit`, `S3`, `C3`, `C6`) | `if (!Mbedo.beginFromPreferences()) { Mbedo.begin(ID, SEC, SSID, PASS); }` | Guard existing `WiFi.begin(...)` with `if (WiFi.status() != WL_CONNECTED)` so NVS credentials aren't overwritten. |
| **ESP8266** (`NodeMCU`, `D1 Mini`) | `Mbedo.begin(ID, SEC, SSID, PASS);` | Use `v1.6.3+` (includes WebSocket ping fix & BearSSL `1024`/`1024` buffer tuning). Avoid `D3`, `D4`, `D8` for relays. |
| **Raspberry Pi Pico W / 2 W** | `Mbedo.begin(ID, SEC, SSID, PASS);` | Uses BearSSL (`MBEDO_HAS_BEARSSL`). Wait for NTP sync before TLS (`Mbedo.run()` handles retries). |
| **Arduino UNO R4 WiFi** | `Mbedo.begin(ID, SEC, SSID, PASS);` | Uses `WiFiS3` / `WiFiSSLClient` with `MBEDO_LOW_MEMORY`. |
| **Nano 33 IoT / MKR WiFi 1010** | `Mbedo.begin(ID, SEC, SSID, PASS);` | Uses `WiFiNINA` + hardware ECC608 TLS. |
| **VEGA ARIES IoT v2.0** | `Mbedo.begin(ID, SEC, SSID, PASS);` | Uses onboard `NINA-W102` (`VEGA_WiFiNINA`). |
| **VEGA ARIES v3.0 / UNO R4 Minima / AVR / STM32** | `Mbedo.beginNoWiFi(ID);` | Pair with `#define MBEDO_NO_WIFI 1` + `MbedoSerialTransport` (USB-C WebSerial) or `Mbedo.setClient(&eth)` (W5500 Ethernet). |

---

## 3. Recipe A: Existing Sensor Sketch (Non-Blocking Upload)

**Before:**
```cpp
void loop() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  delay(5000);
}
```

**After:**
```cpp
#include <MbedoConnect.h>

void setup() {
  Serial.begin(115200);
  dht.begin();
  Mbedo.begin("my_device_id", "YOUR_CLIENT_SECRET", "YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(5000) && Mbedo.isConnected()) {
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t)) Mbedo.set("temperature", t);
    if (!isnan(h)) Mbedo.set("humidity", h);
    Mbedo.send();
  }
}
```

---

## 4. Recipe B: Mixed-Polarity Relays / Actuators (`Active-LOW` + `Active-HIGH`)

When integrating existing relay/LED pins, use one helper so `Web`, physical buttons, and `Mbedo.onCommand(...)` all share the same state variables and polarities:

```cpp
const bool RELAY1_ACTIVE_LOW = true;   // Optocoupler relay: LOW = ON, HIGH = OFF
const bool RELAY2_ACTIVE_LOW = true;
const bool RELAY3_ACTIVE_LOW = false;  // Plain LED or Active-HIGH relay: HIGH = ON, LOW = OFF

bool light1 = false;
bool fan = false;
bool light2 = false;
bool stateDirty = true;

uint8_t relayLevel(bool on, bool activeLow) {
  return activeLow ? (on ? LOW : HIGH) : (on ? HIGH : LOW);
}

void applyChannel(const char* name, bool& stateVar, uint8_t pin, bool activeLow, bool on, const char* source) {
  stateVar = on;
  digitalWrite(pin, relayLevel(stateVar, activeLow));
  stateDirty = true;
  Serial.printf("[%s] %s -> %s\n", source, name, stateVar ? "ON" : "OFF");
}
```

Register matching `onCommand` keys inside `setup()`:

```cpp
Mbedo.setTransport(&wsTransport);
Mbedo.setAutoAck(true);

Mbedo.onCommand("light1", [](JsonVariantConst val) {
  applyChannel("light1", light1, RELAY1, RELAY1_ACTIVE_LOW, MbedoConnect::isOn(val), "Cloud");
});
Mbedo.onCommand("fan", [](JsonVariantConst val) {
  applyChannel("fan", fan, RELAY2, RELAY2_ACTIVE_LOW, MbedoConnect::isOn(val), "Cloud");
});
Mbedo.onCommand("light2", [](JsonVariantConst val) {
  applyChannel("light2", light2, RELAY3, RELAY3_ACTIVE_LOW, MbedoConnect::isOn(val), "Cloud");
});
```

And in `loop()`:
```cpp
if (Mbedo.isConnected() && (stateDirty || Mbedo.every(5000))) {
  stateDirty = false;
  Mbedo.set("light1", light1 ? "ON" : "OFF");
  Mbedo.set("fan",    fan    ? "ON" : "OFF");
  Mbedo.set("light2", light2 ? "ON" : "OFF");
  Mbedo.send();
}
```

> **Tip:** Make sure the appliance keys in Mbedo Connect Spaces (`commandConfig.stateKey`, `onPayload`, `offPayload`) use the exact same key names (`"light1"`, `"fan"`, `"light2"`) and `"ON"` / `"OFF"` strings.

---

## 5. Recipe C: Existing Local `WebServer` + `SoftAP` (`WIFI_AP_STA`)

If your original sketch starts `WiFi.softAP(apSsid, apPassword)` and runs a local `ESP8266WebServer` / `WebServer`, SoftAP alone has no internet access for `connect.mbedo.in`. Keep **both** working simultaneously in `WIFI_AP_STA` mode:

1. Call `Mbedo.begin(CLIENT_ID, CLIENT_SECRET, routerSsid, routerPass);` **first** to connect STA Wi-Fi and sync the NTP clock.
2. Call `WiFi.mode(WIFI_AP_STA);` and match the AP radio channel to the router's channel **after** `Mbedo.begin(...)`:
   ```cpp
   WiFi.mode(WIFI_AP_STA);
   int staChannel = (WiFi.status() == WL_CONNECTED) ? WiFi.channel() : 1;
   WiFi.softAP(apSsid, apPassword, staChannel);
   ```
3. In web route handlers (`/light1`, `/ON`, `/OFF`), use `server.sendHeader("Location", "/"); server.send(303);` (PRG redirect) so refreshing the browser never double-toggles the relay.

See the complete multi-board sketch in [examples/16_LocalWebServer_And_SoftAP](../examples/16_LocalWebServer_And_SoftAP/16_LocalWebServer_And_SoftAP.ino).

---

## 6. Quick Troubleshooting

| Symptom | Likely Cause | Fix |
| :--- | :--- | :--- |
| `[MbedoWs] Ping timeout; reconnecting.` right on command arrival | Pre-`v1.6.3` WebSocket `millis()` wrap bug | Upgrade library to `v1.6.3+` (or set `wsTransport.setPingInterval(0)` on `v1.6.2`). |
| `BearSSL err=62` (chain trust anchor) on ESP8266 | Old library PEM formatting or wrong NTP clock | Upgrade to `v1.6.2+` and allow NTP sync (`time >= 1700000000`) to complete. |
| `BearSSL err=0, heap=~9920` when running `WebServer` + `SoftAP` | Default 16 KB BearSSL RX buffer exhausts heap | Upgrade to `v1.6.3+` (auto-tunes `1024`/`1024`) or call `wsTransport.setTlsBufferSizes(1024, 1024)`. |
| SoftAP works locally, cloud stops connecting in `WIFI_AP_STA` | SoftAP defaulted to channel 1 vs router channel | Pass `WiFi.channel()` into `WiFi.softAP(ssid, pass, staChannel)` after `Mbedo.begin(...)`. |
| Serial logs show `[Cloud] light1 -> ON` but relay stays OFF | `ACTIVE_LOW` polarity mismatch or wiring/pin fault | Flip `ACTIVE_LOW` boolean or test pin with `D5`/`D6`/`D7` + common `GND`. Avoid `D3`/`D4`/`D8` on ESP8266. |
| Need raw incoming JSON debug | Unsure what Spaces payload key arrived | Register `Mbedo.onAnyCommand([](JsonObjectConst cmd) { serializeJson(cmd, Serial); Serial.println(); });`. |
