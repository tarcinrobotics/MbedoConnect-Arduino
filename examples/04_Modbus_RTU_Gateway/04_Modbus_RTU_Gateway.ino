#include <MbedoConnect.h>
#include <MbedoModbus.h>

/**
 * Modbus RTU (RS-485) -> Mbedo Connect Cloud Gateway Example.
 * Polls an RS-485 energy meter / sensor PLC and exposes coil & setpoint commands to Spaces.
 */

#if defined(ESP32)
  constexpr int RS485_RX_PIN    = 16;
  constexpr int RS485_TX_PIN    = 17;
  constexpr int RS485_DE_RE_PIN = 4;
  MbedoModbusRTU modbus(Serial2, RS485_DE_RE_PIN);
#else
  constexpr int RS485_DE_RE_PIN = 4;
  MbedoModbusRTU modbus(Serial1, RS485_DE_RE_PIN);
#endif

void setup() {
  Serial.begin(115200);

#if defined(ESP32)
  Serial2.begin(9600, SERIAL_8N1, RS485_RX_PIN, RS485_TX_PIN);
  Mbedo.beginFromPreferences();
#else
  Serial1.begin(9600);
  Mbedo.begin("YOUR_CLIENT_ID", "YOUR_CLIENT_SECRET", "YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
#endif

  // Map Modbus slave #1 registers to Mbedo telemetry keys
  modbus.mapInputFloat(1, 0x0000, "voltage_v");
  modbus.mapInputFloat(1, 0x0002, "current_a");
  modbus.mapHoldingU16(1, 0x0100, "motor_rpm", 1.0f);
  modbus.mapCoil(1, 0x0001, "pump1");

  // Bind Mbedo Spaces / Control Deck commands directly to Modbus writes
  modbus.bindCoilCommand(1, 0x0001, "pump1");
  modbus.bindRegisterCommand(1, 0x0100, "set_rpm");

  modbus.setPollInterval(2000);
  Mbedo.addAdapter(&modbus);
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(5000) && Mbedo.isConnected()) {
    Mbedo.send();
  }
}
