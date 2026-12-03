#include <MbedoConnect.h>
#include <MbedoLora.h>

/**
 * Sub-GHz LoRa Field Gateway Example using zero-dependency UART AT LoRa (RYLR998 / LoRa-E5).
 * - Receives JSON telemetry from remote LoRa nodes (+RCV=10,len,{"temp":28.4},-65,7.5)
 *   and merges them into Mbedo.send() with alias prefixing & radio RSSI/SNR metrics.
 * - Routes bound cloud commands ("valve1") straight back down to LoRa node "10".
 */

#if defined(ESP32)
  #define LORA_SERIAL Serial2
#else
  #define LORA_SERIAL Serial1
#endif

MbedoLoraAtLink loraLink(LORA_SERIAL, MBEDO_LORA_RYLR);
MbedoLoraGateway loraGateway(loraLink);

void setup() {
  Serial.begin(115200);
#if defined(ESP32)
  LORA_SERIAL.begin(115200, SERIAL_8N1, 16, 17);
#else
  LORA_SERIAL.begin(115200);
#endif

  loraGateway.addNode("10", "greenhouse");
  loraGateway.setPrefixWithAlias(true);
  loraGateway.setIncludeRadioMetrics(true);
  loraGateway.bindCommandAlias("valve1", "greenhouse");

  Mbedo.addAdapter(&loraGateway);
  Mbedo.setOfflineBuffer(true);

#if defined(ESP32)
  Mbedo.beginFromPreferences();
#else
  Mbedo.begin("YOUR_CLIENT_ID", "YOUR_CLIENT_SECRET", "YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
#endif
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(5000) && Mbedo.isConnected()) {
    Mbedo.set("lora_rx_count", static_cast<long>(loraGateway.getRxPacketCount()));
    Mbedo.send();
  }
}
