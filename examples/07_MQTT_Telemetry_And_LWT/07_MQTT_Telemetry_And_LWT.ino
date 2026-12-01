#include <MbedoConnect.h>
#include <MbedoMqttTransport.h>

/**
 * Native MQTT 3.1.1 / MQTTS Telemetry + QoS 1 Commands + LWT Presence Example.
 * Publishes telemetry to mbedo/<clientId>/telemetry, subscribes to mbedo/<clientId>/commands,
 * and configures retained "online"/"offline" LWT on mbedo/<clientId>/status.
 */

constexpr int RELAY_PIN = 4;

MbedoMqttTransport mqttTransport("mqtt.mbedo.in", 8883, true);

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);

  mqttTransport.setQos(1);
  mqttTransport.setKeepAliveInterval(30);
  Mbedo.setTransport(&mqttTransport);

#if defined(ESP32)
  Mbedo.beginFromPreferences();
#else
  Mbedo.begin("YOUR_CLIENT_ID", "YOUR_CLIENT_SECRET", "YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
#endif

  Mbedo.onCommand("toggle_relay", [](JsonVariantConst val) {
    bool isOn = MbedoConnect::isOn(val);
    digitalWrite(RELAY_PIN, isOn ? HIGH : LOW);
    Serial.print("[MQTT] toggle_relay -> ");
    Serial.println(isOn ? "ON" : "OFF");
  });
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(5000) && Mbedo.isConnected()) {
    Mbedo.set("temperature", 26.0f);
    Mbedo.set("relay", digitalRead(RELAY_PIN) == HIGH ? "ON" : "OFF");
    Mbedo.send();
  }
}
