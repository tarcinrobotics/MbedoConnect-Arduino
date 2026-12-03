#include <MbedoConnect.h>
#include <MbedoBleProvisioning.h>

/**
 * Zero-Secret BLE GATT Wi-Fi & Device Provisioning Example (ESP32 & ArduinoBLE).
 * - Advertises "MbedoConnect-XXXX" over BLE when unprovisioned.
 * - Accepts JSON {"id":"...","secret":"...","ssid":"...","pass":"..."} on the
 *   GATT write characteristic (4d626564-6f00-4001-b5a3-000000000002).
 * - Saves credentials to ESP32 NVS Flash and stops BLE automatically once online.
 *
 * ESP32 Note: Combining Wi-Fi + TLS + BLE (~1.88 MB) exceeds the default 1.3 MB
 * app partition. Select Tools -> Partition Scheme -> Huge APP (3MB No OTA) or
 * Minimal SPIFFS (1.9MB APP with OTA) when flashing ESP32.
 */

#if MBEDO_HAS_BLE_PROV
MbedoBleProvisioning bleProv("MbedoConnect");
#endif

void setup() {
  Serial.begin(115200);
  Mbedo.setOfflineBuffer(true);

#if defined(ESP32)
  Mbedo.beginFromPreferences();
#else
  // Or call Mbedo.begin(...) once provisioned via BLE callback
#endif

#if MBEDO_HAS_BLE_PROV
  bleProv.setAutoStartWhenUnprovisioned(true);
  bleProv.setAutoStopOnConnect(true, 3000);
  Mbedo.addAdapter(&bleProv);
#endif
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(5000) && Mbedo.isConnected()) {
    Mbedo.set("uptime_s", static_cast<long>(millis() / 1000));
    Mbedo.send();
  }
}
