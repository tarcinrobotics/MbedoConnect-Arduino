#include <MbedoConnect.h>
#include <MbedoModbus.h>

/**
 * Modbus TCP -> Mbedo Connect Cloud Bridge Example.
 * Connects over LAN (port 502) to a PLC or solar inverter and relays telemetry + control commands.
 */

const char* PLC_HOST      = "192.168.1.50";
const uint16_t PLC_PORT   = 502;
const uint8_t PLC_UNIT_ID = 1;

MbedoModbusTCP plc(PLC_HOST, PLC_PORT);

void setup() {
  Serial.begin(115200);

#if defined(ESP32)
  Mbedo.beginFromPreferences();
#else
  Mbedo.begin("YOUR_CLIENT_ID", "YOUR_CLIENT_SECRET", "YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
#endif

  plc.mapHoldingU16(PLC_UNIT_ID, 0, "tank_level_pct", 0.1f);
  plc.mapHoldingS16(PLC_UNIT_ID, 1, "boiler_temp_c", 0.1f);
  plc.mapCoil(PLC_UNIT_ID, 0, "valve1");

  plc.bindCoilCommand(PLC_UNIT_ID, 0, "valve1");
  plc.bindRegisterCommand(PLC_UNIT_ID, 2, "set_target_temp", 0.1f, true);

  plc.setPollInterval(2000);
  Mbedo.addAdapter(&plc);
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(5000) && Mbedo.isConnected()) {
    Mbedo.send();
  }
}
