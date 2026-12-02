/**
 * Wired Ethernet (W5100 / W5500 Shield) Example using MbedoConnect SDK.
 *
 * Works across:
 *   - Arduino Mega 2560 / Uno + Ethernet Shield
 *   - STM32 Nucleo / BluePill + W5500 SPI Ethernet
 *   - VEGA ARIES v3.0 + W5500 SPI Ethernet
 *   - ESP32 / Raspberry Pi Pico / UNO R4 Minima + W5500
 *
 * Define MBEDO_NO_WIFI before #include <MbedoConnect.h> when targeting boards
 * with no onboard Wi-Fi library (EthernetClient handles TCP transport directly).
 */
#define MBEDO_NO_WIFI 1

#include <SPI.h>
#include <Ethernet.h>
#include <MbedoConnect.h>
#include <MbedoWsTransport.h>

// Replace with your board MAC, Mbedo Connect credentials & device ID
byte mac[] = { 0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED };
const char* CLIENT_ID     = "eth_w5500_node_01";
const char* CLIENT_SECRET = "YOUR_CLIENT_SECRET";

constexpr int RELAY_PIN = 7;

EthernetClient ethClient;
// EthernetClient is plain TCP: connect over ws:// (or local LAN ingestion)
// or pass an SSLClient wrapper with isTls = true for wss://.
MbedoWsTransport wsTransport("ws://connect.mbedo.in/api/v1/ws");

bool ethernetLinkReady() {
  Ethernet.maintain();
  return Ethernet.linkStatus() != LinkOFF;
}

void setup() {
  Serial.begin(115200);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);

  // Optional custom CS pin for W5500 modules (e.g. pin 10 on AVR/UNO, PA4 on STM32)
  // Ethernet.init(10);

  if (Ethernet.begin(mac) == 0) {
    Serial.println(F("[Ethernet] DHCP failed; check cable & W5500 wiring."));
    while (true) {
      delay(1000);
    }
  }
  Serial.print(F("[Ethernet] IP: "));
  Serial.println(Ethernet.localIP());

  Mbedo.setClient(&ethClient, /*isTls=*/false);
  Mbedo.setLinkCheck(ethernetLinkReady);
  Mbedo.setTransport(&wsTransport);
  Mbedo.setAutoAck(true);
  Mbedo.beginNoWiFi(CLIENT_ID, CLIENT_SECRET);

  Mbedo.onCommand("relay1", [](JsonVariantConst val) {
    bool isOn = MbedoConnect::isOn(val);
    digitalWrite(RELAY_PIN, isOn ? HIGH : LOW);
    Serial.print(F("[Ethernet] relay1 -> "));
    Serial.println(isOn ? F("ON") : F("OFF"));
  });
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(3000) && Mbedo.isConnected()) {
    Mbedo.set("relay1", digitalRead(RELAY_PIN) == HIGH ? "ON" : "OFF");
    Mbedo.set("analog0", analogRead(A0));
    Mbedo.send();
  }
}
