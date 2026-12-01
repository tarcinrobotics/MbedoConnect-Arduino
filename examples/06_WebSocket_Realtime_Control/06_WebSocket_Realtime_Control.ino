#include <MbedoConnect.h>
#include <MbedoWsTransport.h>

/**
 * Real-Time WebSocket (wss://) Telemetry & Spaces Control Example.
 * Maintains a persistent TLS WebSocket over port 443 for sub-50 ms command push.
 */

constexpr int RELAY_PIN = 4;

MbedoWsTransport wsTransport("wss://connect.mbedo.in/api/v1/ws");

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);

  wsTransport.setPingInterval(20000);
  Mbedo.setTransport(&wsTransport);

#if defined(ESP32)
  Mbedo.beginFromPreferences();
#else
  Mbedo.begin("YOUR_CLIENT_ID", "YOUR_CLIENT_SECRET", "YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
#endif

  Mbedo.onCommand("relay1", [](JsonVariantConst val) {
    bool isOn = MbedoConnect::isOn(val);
    digitalWrite(RELAY_PIN, isOn ? HIGH : LOW);
    Serial.print("[WS Push] relay1 -> ");
    Serial.println(isOn ? "ON" : "OFF");
  });
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(3000) && Mbedo.isConnected()) {
    Mbedo.set("temperature", 25.2f);
    Mbedo.set("relay1", digitalRead(RELAY_PIN) == HIGH ? "ON" : "OFF");
    Mbedo.send();
  }
}
