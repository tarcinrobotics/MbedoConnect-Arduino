/**
 * Existing Local WebServer + SoftAP + MbedoConnect Cloud Integration Example
 *
 * Demonstrates how to preserve a local LAN/SoftAP HTML Control Panel alongside
 * real-time Mbedo Connect WebSocket (wss://) switching on ESP8266 or ESP32:
 *   - Supports mixed Active-LOW / Active-HIGH relays cleanly via one helper
 *   - Keeps WiFi.softAP(...) alive on the same radio channel via WIFI_AP_STA
 *   - Uses stateDirty so local Web toggles sync back to Spaces / Control Deck immediately
 */

#include <MbedoConnect.h>
#include <MbedoWsTransport.h>

#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <ESP8266WebServer.h>
  ESP8266WebServer server(80);
  #define PIN_LIGHT1 D6
  #define PIN_FAN    D7
  #define PIN_LIGHT2 D5
#elif defined(ESP32)
  #include <WiFi.h>
  #include <WebServer.h>
  WebServer server(80);
  #define PIN_LIGHT1 12
  #define PIN_FAN    13
  #define PIN_LIGHT2 14
#else
  #error "This example targets ESP8266 or ESP32 WebServer boards."
#endif

// 1. Mbedo Connect Device Credentials
const char* CLIENT_ID     = "YOUR_CLIENT_ID";
const char* CLIENT_SECRET = "YOUR_CLIENT_SECRET";

// 2. Internet Router / Hotspot Wi-Fi (required for Mbedo Connect Cloud)
const char* wifiSsid      = "YOUR_ROUTER_SSID";
const char* wifiPassword  = "YOUR_ROUTER_PASSWORD";

// 3. Local ESP Access Point (offline/local webpage fallback)
const char* apSsid        = "Home_Control";
const char* apPassword    = "12345678";

// Per-channel relay polarities (true = Active-LOW optocoupler relay, false = Active-HIGH LED/relay)
const bool RELAY1_ACTIVE_LOW = true;
const bool RELAY2_ACTIVE_LOW = true;
const bool RELAY3_ACTIVE_LOW = false;

MbedoWsTransport wsTransport("wss://connect.mbedo.in/api/v1/ws");

bool light1     = false;
bool fan        = false;
bool light2     = false;
bool stateDirty = true;

uint8_t relayLevel(bool on, bool activeLow) {
  return activeLow ? (on ? LOW : HIGH) : (on ? HIGH : LOW);
}

void setApplianceState(const char* name, bool& stateVar, uint8_t pin, bool activeLow, bool on, const char* source) {
  stateVar = on;
  const uint8_t level = relayLevel(stateVar, activeLow);
  digitalWrite(pin, level);
  stateDirty = true;

  Serial.print('[');
  Serial.print(source);
  Serial.print(F("] "));
  Serial.print(name);
  Serial.print(F(" (GPIO"));
  Serial.print(pin);
  Serial.print('=');
  Serial.print(level == HIGH ? F("HIGH") : F("LOW"));
  Serial.print(F(") -> "));
  Serial.println(stateVar ? F("ON") : F("OFF"));
}

String renderHtmlCard(const char* title, const char* route, bool isOn) {
  String card = F("<div class='card'><h3>");
  card += title;
  card += F("</h3><p>Status: <b>");
  card += isOn ? F("ON") : F("OFF");
  card += F("</b></p><a href='");
  card += route;
  card += F("'><button class='");
  card += isOn ? F("on") : F("off");
  card += F("'>");
  card += isOn ? F("TURN OFF") : F("TURN ON");
  card += F("</button></a></div>");
  return card;
}

String webpage() {
  String html = F(
    "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width, initial-scale=1'>"
    "<title>Home Control</title><style>"
    "body{font-family:Arial;text-align:center;background:#eef2f7;margin:0;padding:16px;}"
    ".card{background:#fff;margin:12px auto;padding:18px;border-radius:12px;max-width:340px;box-shadow:0 2px 8px #ccc;}"
    "button{padding:12px 26px;border:none;border-radius:8px;color:#fff;font-size:16px;cursor:pointer;}"
    ".on{background:#16a34a;}.off{background:#dc2626;}"
    "</style></head><body><h2>HOME CONTROL PANEL</h2>");
  html += renderHtmlCard("Light 1", "/light1", light1);
  html += renderHtmlCard("Fan", "/fan", fan);
  html += renderHtmlCard("Light 2", "/light2", light2);
  html += F("</body></html>");
  return html;
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_LIGHT1, OUTPUT);
  pinMode(PIN_FAN, OUTPUT);
  pinMode(PIN_LIGHT2, OUTPUT);

  digitalWrite(PIN_LIGHT1, relayLevel(light1, RELAY1_ACTIVE_LOW));
  digitalWrite(PIN_FAN,    relayLevel(fan,    RELAY2_ACTIVE_LOW));
  digitalWrite(PIN_LIGHT2, relayLevel(light2, RELAY3_ACTIVE_LOW));

  // Persistent WebSocket (wss://) for instant cloud ON/OFF switching
  Mbedo.setTransport(&wsTransport);
  Mbedo.setAutoAck(true);

#if defined(ESP32)
  if (!Mbedo.beginFromPreferences()) {
    Mbedo.begin(CLIENT_ID, CLIENT_SECRET, wifiSsid, wifiPassword);
  }
#else
  Mbedo.begin(CLIENT_ID, CLIENT_SECRET, wifiSsid, wifiPassword);
#endif

  // Enable SoftAP AFTER Mbedo.begin(...) on the router's Wi-Fi channel
  WiFi.mode(WIFI_AP_STA);
  int staChannel = (WiFi.status() == WL_CONNECTED) ? WiFi.channel() : 1;
  WiFi.softAP(apSsid, apPassword, staChannel);

  Serial.print(F("SoftAP IP: http://"));
  Serial.println(WiFi.softAPIP());
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print(F("LAN WebServer IP: http://"));
    Serial.println(WiFi.localIP());
  }

  // Cloud command bindings (match keys in Mbedo Connect Spaces / Control Deck)
  Mbedo.onCommand("light1", [](JsonVariantConst val) {
    setApplianceState("light1", light1, PIN_LIGHT1, RELAY1_ACTIVE_LOW, MbedoConnect::isOn(val), "Cloud");
  });
  Mbedo.onCommand("fan", [](JsonVariantConst val) {
    setApplianceState("fan", fan, PIN_FAN, RELAY2_ACTIVE_LOW, MbedoConnect::isOn(val), "Cloud");
  });
  Mbedo.onCommand("light2", [](JsonVariantConst val) {
    setApplianceState("light2", light2, PIN_LIGHT2, RELAY3_ACTIVE_LOW, MbedoConnect::isOn(val), "Cloud");
  });

  // Local LAN / SoftAP webpage routes (PRG 303 redirect prevents double-toggle on refresh)
  server.on("/light1", []() {
    setApplianceState("light1", light1, PIN_LIGHT1, RELAY1_ACTIVE_LOW, !light1, "Web");
    server.sendHeader("Location", "/");
    server.send(303);
  });
  server.on("/fan", []() {
    setApplianceState("fan", fan, PIN_FAN, RELAY2_ACTIVE_LOW, !fan, "Web");
    server.sendHeader("Location", "/");
    server.send(303);
  });
  server.on("/light2", []() {
    setApplianceState("light2", light2, PIN_LIGHT2, RELAY3_ACTIVE_LOW, !light2, "Web");
    server.sendHeader("Location", "/");
    server.send(303);
  });
  server.on("/", []() {
    server.send(200, "text/html", webpage());
  });

  server.begin();
}

void loop() {
  Mbedo.run();
  server.handleClient();

  if (Mbedo.isConnected() && (stateDirty || Mbedo.every(5000))) {
    stateDirty = false;
    Mbedo.set("light1", light1 ? "ON" : "OFF");
    Mbedo.set("fan",    fan    ? "ON" : "OFF");
    Mbedo.set("light2", light2 ? "ON" : "OFF");
    Mbedo.send();
  }
}
