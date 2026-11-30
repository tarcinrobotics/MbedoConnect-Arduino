#include <MbedoConnect.h>

/**
 * Bidirectional Mbedo Spaces & 2.5D SCADA Control Example.
 * Handles ON/OFF toggles plus analog speed/level slider values cleanly over HTTPS.
 */

constexpr int LIGHT_PIN = 2;
constexpr int FAN_PIN   = 4;

bool lightState = false;
bool fanState   = false;
int  fanSpeed   = 0;

void setup() {
  Serial.begin(115200);
  pinMode(LIGHT_PIN, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);

  Mbedo.beginFromPreferences();

  Mbedo.onCommand("chandelier", [](JsonVariantConst val) {
    lightState = (val.as<String>() == "ON" || val.as<int>() == 1);
    digitalWrite(LIGHT_PIN, lightState ? HIGH : LOW);
  });

  Mbedo.onCommand("fan1", [](JsonVariantConst val) {
    fanState = (val.as<String>() == "ON" || val.as<int>() == 1);
    digitalWrite(FAN_PIN, fanState ? HIGH : LOW);
  });

  Mbedo.onCommand("fan1_speed", [](JsonVariantConst val) {
    fanSpeed = constrain(val.as<int>(), 0, 5);
    Serial.printf("[Spaces] Fan 1 speed set to %d/5\n", fanSpeed);
  });
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(3000) && Mbedo.isConnected()) {
    Mbedo.set("chandelier", lightState ? "ON" : "OFF");
    Mbedo.set("fan1", fanState ? "ON" : "OFF");
    Mbedo.set("fan1_speed", fanSpeed);
    Mbedo.send();
  }
}
