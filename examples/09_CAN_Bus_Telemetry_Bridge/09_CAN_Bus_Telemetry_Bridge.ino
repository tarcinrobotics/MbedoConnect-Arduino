#include <MbedoConnect.h>
#include <MbedoCan.h>

/**
 * CAN / TWAI Bus -> Mbedo Connect Industrial Telemetry Bridge (ESP32 TWAI & UNO R4 WiFi CAN).
 * Decodes CAN frames into cloud telemetry and transmits control frames from Spaces commands.
 */

#if defined(ESP32)
  constexpr int CAN_TX_PIN = 5;
  constexpr int CAN_RX_PIN = 4;
  MbedoCanAdapter canBus(CAN_TX_PIN, CAN_RX_PIN, 500000);
#else
  MbedoCanAdapter canBus(500000);
#endif

void setup() {
  Serial.begin(115200);
  Mbedo.setOfflineBuffer(true);

#if defined(ESP32)
  Mbedo.beginFromPreferences();
#else
  Mbedo.begin("YOUR_CLIENT_ID", "YOUR_CLIENT_SECRET", "YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
#endif

  // Example EV/BMS CAN ID 0x100: bytes 0..1 = pack_voltage (0.1V), bytes 2..3 = pack_temp (0.1C)
  canBus.mapSignalU16(0x100, 0, "pack_voltage_v", true, 0.1f);
  canBus.mapSignalS16(0x100, 2, "pack_temp_c", true, 0.1f);
  canBus.mapSignalU8(0x101, 0, "soc_pct", 1.0f);

  // Cloud command "charge_enable" -> CAN ID 0x200 byte 0
  canBus.bindCommandBool("charge_enable", 0x200, 0);
  Mbedo.addAdapter(&canBus);
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(3000)) {
    Mbedo.send();
  }
}
