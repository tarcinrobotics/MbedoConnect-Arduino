#include <MbedoConnect.h>

/**
 * Bidirectional Control Deck + Mbedo Spaces & 2.5D SCADA Control Example.
 * Handles ON/OFF toggles, Control Deck PWM slider values, and Spaces appliances cleanly over HTTPS.
 */

constexpr int LIGHT_PIN = 2;
constexpr int FAN_PIN   = 4;

bool relayState = false;
bool lightState = false;
bool fanState   = false;
int  pwmSpeed   = 0;

void setup() {
  Serial.begin(115200);
  pinMode(LIGHT_PIN, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);

#if defined(ESP32)
  Mbedo.beginFromPreferences();
#else
  Mbedo.begin("YOUR_CLIENT_ID", "YOUR_CLIENT_SECRET", "YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
#endif

  // Control Deck digital switch & PWM slider handlers
  Mbedo.onCommand("toggle_relay", [](JsonVariantConst val) {
    relayState = MbedoConnect::isOn(val);
    digitalWrite(FAN_PIN, relayState ? HIGH : LOW);
    Serial.print("[ControlDeck] toggle_relay -> ");
    Serial.println(relayState ? "ON" : "OFF");
  });

  Mbedo.onCommand("set_speed", [](JsonVariantConst val) {
    pwmSpeed = constrain(val.as<int>(), 0, 100);
    Serial.print("[ControlDeck] set_speed -> ");
    Serial.print(pwmSpeed);
    Serial.println("%");
  });

  // Spaces 2.5D / SCADA appliance handlers
  Mbedo.onCommand("chandelier", [](JsonVariantConst val) {
    lightState = MbedoConnect::isOn(val);
    digitalWrite(LIGHT_PIN, lightState ? HIGH : LOW);
  });

  Mbedo.onCommand("fan1", [](JsonVariantConst val) {
    fanState = MbedoConnect::isOn(val);
    digitalWrite(FAN_PIN, fanState ? HIGH : LOW);
  });
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(3000) && Mbedo.isConnected()) {
    Mbedo.set("relay", relayState ? "ON" : "OFF");
    Mbedo.set("pwm_speed", pwmSpeed);
    Mbedo.set("chandelier", lightState ? "ON" : "OFF");
    Mbedo.set("fan1", fanState ? "ON" : "OFF");
    Mbedo.send();
  }
}
