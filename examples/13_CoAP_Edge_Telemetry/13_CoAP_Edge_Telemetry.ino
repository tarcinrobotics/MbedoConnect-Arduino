#include <MbedoConnect.h>
#include <MbedoCoapTransport.h>

/**
 * Low-Latency RFC 7252 CoAP (over UDP) Edge Telemetry Example.
 * Works on Wi-Fi boards (ESP32, ESP8266, Pico W, UNO R4 WiFi, Nano 33 IoT)
 * or wired Ethernet boards by passing coapTransport.setUdp(ethUdp).
 */

constexpr int RELAY_PIN = 4;

// Point to your Mbedo Edge / CoAP gateway on LAN or cloud
MbedoCoapTransport coapTransport("coap://192.168.1.20:5683/api/v1/telemetry");

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);

  coapTransport.setConfirmable(true);   // Confirmable (CON) with ACK + retry
  coapTransport.setMaxRetries(2);
  Mbedo.setTransport(&coapTransport);
  Mbedo.setAutoAck(true);

#if defined(ESP32)
  Mbedo.beginFromPreferences();
#else
  Mbedo.begin("YOUR_CLIENT_ID", "YOUR_CLIENT_SECRET", "YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
#endif

  Mbedo.onCommand("relay1", [](JsonVariantConst val) {
    bool isOn = MbedoConnect::isOn(val);
    digitalWrite(RELAY_PIN, isOn ? HIGH : LOW);
    Serial.print(F("[CoAP] relay1 -> "));
    Serial.println(isOn ? F("ON") : F("OFF"));
  });
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(2000) && Mbedo.isConnected()) {
    Mbedo.set("temperature", 24.8f);
    Mbedo.set("relay1", digitalRead(RELAY_PIN) == HIGH ? "ON" : "OFF");
    Mbedo.send();
  }
}
