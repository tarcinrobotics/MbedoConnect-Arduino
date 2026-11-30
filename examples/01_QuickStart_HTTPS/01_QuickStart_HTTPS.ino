#include <MbedoConnect.h>

// Standard HTTPS QuickStart (~20 lines total)
// URLs, Root CA certificates, headers & JSON serialization are handled inside MbedoConnect.

const char* CLIENT_ID     = "esp32_living_room_hub";
const char* CLIENT_SECRET = "YOUR_CLIENT_SECRET";
const char* WIFI_SSID     = "Home_WiFi";
const char* WIFI_PASS     = "SecretPass123";

float temperature = 25.4f;

void setup() {
  Serial.begin(115200);
  Mbedo.begin(CLIENT_ID, CLIENT_SECRET, WIFI_SSID, WIFI_PASS);
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(3000)) {
    temperature += random(-5, 6) / 10.0f;
    Mbedo.set("temperature", temperature);
    Mbedo.set("humidity", 56.0f);
    Mbedo.send();
  }
}
