#include <MbedoConnect.h>

/**
 * Zero-Secret Sketch using ESP32 NVS Flash (<Preferences.h>).
 * No Wi-Fi passwords or client secrets appear in your .ino code!
 *
 * Provision once via Mbedo Connect -> Devices -> WebSerial -> "Provision to ESP32 NVS",
 * or type over USB Serial Monitor at 115200 baud:
 *   MBEDO_PROVISION:{"id":"esp32_living_room_hub","secret":"sec_...","ssid":"Home_WiFi","pass":"SecretPass123"}
 */

constexpr int RELAY_PIN = 4;

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);

  Mbedo.beginFromPreferences();

  Mbedo.onCommand("relay1", [](JsonVariantConst val) {
    bool isOn = (val.as<String>() == "ON" || val.as<int>() == 1);
    digitalWrite(RELAY_PIN, isOn ? HIGH : LOW);
    Serial.printf("[Spaces] relay1 -> %s\n", isOn ? "ON" : "OFF");
  });
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(3000) && Mbedo.isConnected()) {
    Mbedo.set("temperature", 24.8f);
    Mbedo.set("relay1", digitalRead(RELAY_PIN) == HIGH ? "ON" : "OFF");
    Mbedo.send();
  }
}
