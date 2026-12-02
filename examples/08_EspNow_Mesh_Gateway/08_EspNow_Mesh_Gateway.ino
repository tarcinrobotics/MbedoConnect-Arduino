#include <MbedoConnect.h>
#include <MbedoEspNow.h>

/**
 * ESP-NOW Multi-Node Mesh -> Mbedo Connect Cloud Gateway (ESP32 & ESP8266).
 * Sensor nodes send compact JSON over ESP-NOW (e.g. {"temp":25.4,"hum":58});
 * this gateway forwards telemetry over HTTPS/WS and routes commands back to peers.
 */

const uint8_t NODE1_MAC[6] = {0x24, 0x6F, 0x28, 0xAA, 0xBB, 0x01};

MbedoEspNowGateway espNow;

void setup() {
  Serial.begin(115200);

  // Buffer up to 8 snapshots if Wi-Fi drops briefly
  Mbedo.setOfflineBuffer(true);

#if defined(ESP32)
  Mbedo.beginFromPreferences();
#else
  Mbedo.begin("YOUR_CLIENT_ID", "YOUR_CLIENT_SECRET", "YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
#endif

  espNow.setPrefixWithAlias(true);
  espNow.addPeer(NODE1_MAC, "room1");
  espNow.bindCommandAlias("relay1", "room1");
  Mbedo.addAdapter(&espNow);
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(5000)) {
    Mbedo.send();
  }
}
