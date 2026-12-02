/**
 * Universal USB-C / UART Serial Bridge Example using MbedoConnect SDK.
 *
 * Works on ANY Arduino board (even with zero Wi-Fi/Ethernet hardware):
 *   - Arduino Uno / Nano / Mega 2560 (AVR)
 *   - Arduino UNO R4 Minima
 *   - Raspberry Pi Pico (non-W RP2040)
 *   - VEGA ARIES v2.0 / v3.0 (USB-C WebSerial Bridge)
 *   - STM32 / ESP32 / ESP8266
 *
 * Open "WebSerial Bridge" on connect.mbedo.in to stream JSON telemetry directly
 * into the cloud dashboard and send JSON commands back over Serial.
 */
#define MBEDO_NO_WIFI 1

#include <MbedoConnect.h>
#include <MbedoSerialTransport.h>

const char* CLIENT_ID = "usb_serial_device_01";
constexpr int STATUS_LED_PIN = LED_BUILTIN;

MbedoSerialTransport serialBridge(Serial);
bool ledState = false;

void setup() {
  Serial.begin(115200);
  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(STATUS_LED_PIN, LOW);

  Mbedo.setTransport(&serialBridge);
  Mbedo.beginNoWiFi(CLIENT_ID);

  Mbedo.onCommand("led", [](JsonVariantConst val) {
    ledState = MbedoConnect::isOn(val);
    digitalWrite(STATUS_LED_PIN, ledState ? HIGH : LOW);
  });
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(3000)) {
    Mbedo.set("led", ledState ? "ON" : "OFF");
    Mbedo.set("analog0", analogRead(A0));
    Mbedo.send();
  }
}
