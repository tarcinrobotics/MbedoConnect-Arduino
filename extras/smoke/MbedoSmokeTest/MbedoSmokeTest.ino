#include <MbedoConnect.h>
#include <MbedoModbus.h>
#include <MbedoWsTransport.h>
#include <MbedoMqttTransport.h>
#include <MbedoCoapTransport.h>
#include <MbedoLora.h>

#if defined(ESP32) || defined(ESP8266)
  #include <MbedoEspNow.h>
  #include <MbedoOta.h>
  #include <MbedoCaptivePortal.h>
#endif

#if defined(ESP32) || defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_UNOWIFIR4) || defined(ARDUINO_ARCH_RENESAS)
  #include <MbedoCan.h>
#endif

MbedoModbusTCP modbusTcp("192.168.1.50", 502);
MbedoWsTransport wsTransport("wss://connect.mbedo.in/api/v1/ws");
MbedoMqttTransport mqttTransport("mqtt.mbedo.in", 8883, true);
MbedoCoapTransport coapTransport("coap://192.168.1.20:5683/api/v1/telemetry");
MbedoLoraAtLink loraLink(Serial, MBEDO_LORA_RYLR);
MbedoLoraGateway loraGateway(loraLink);

#if defined(ESP32) || defined(ESP8266)
MbedoEspNowGateway espNow;
MbedoOta ota;
MbedoCaptivePortal portal("MbedoSmoke");
#endif

#if defined(ESP32) || defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_UNOWIFIR4) || defined(ARDUINO_ARCH_RENESAS)
MbedoCanAdapter canBus(500000);
#endif

void setup() {
  Serial.begin(115200);
  Mbedo.setOfflineBuffer(true);
  Mbedo.setAutoAck(true);
  Mbedo.setKeepAlive(true);
  Mbedo.setTransport(&wsTransport);
  Mbedo.setTransport(&mqttTransport);
  Mbedo.setTransport(&coapTransport);
  Mbedo.setTransport(nullptr);

  loraGateway.addNode("10", "n10");
  Mbedo.addAdapter(&loraGateway);

  modbusTcp.mapHoldingU16(1, 0, "smoke_reg");
  modbusTcp.bindCoilCommand(1, 0, "smoke_coil");
  Mbedo.addAdapter(&modbusTcp);

#if defined(ESP32) || defined(ESP8266)
  uint8_t mac[6] = {0x24, 0x6F, 0x28, 0x00, 0x00, 0x01};
  espNow.addPeer(mac, "n1");
  espNow.bindCommandAlias("relay1", "n1");
  Mbedo.addAdapter(&espNow);

  ota.setCommandKey("ota_update");
  Mbedo.addAdapter(&ota);

  portal.setAutoStartOnDisconnect(false);
  Mbedo.addAdapter(&portal);
#endif

#if defined(ESP32) || defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_UNOWIFIR4) || defined(ARDUINO_ARCH_RENESAS)
  canBus.mapSignalU16(0x100, 0, "can_v");
  canBus.bindCommandBool("can_en", 0x200, 0);
  Mbedo.addAdapter(&canBus);
#endif

  Mbedo.begin("smoke_id", "smoke_secret", "smoke_ssid", "smoke_pass");
}

void loop() {
  Mbedo.run();
  if (Mbedo.every(5000)) {
    Mbedo.set("smoke", 1);
    Mbedo.send();
  }
}
