#pragma once

#include <Arduino.h>
#include "MbedoConfig.h"
#include "MbedoConnect.h"
#include "MbedoAdapter.h"

#if defined(ESP32) || defined(ESP8266)

#if defined(ESP32)
  #include <WiFi.h>
  #include <esp_now.h>
  #include <esp_idf_version.h>
#else
  #include <ESP8266WiFi.h>
  extern "C" {
    #include <espnow.h>
  }
#endif

/**
 * Zero-dependency ESP-NOW local mesh gateway adapter for ESP32 & ESP8266.
 * Receives JSON telemetry packets from battery/edge ESP-NOW nodes into Mbedo.send()
 * and forwards bound cloud commands back down to peer MAC addresses.
 */
class MbedoEspNowGateway : public IMbedoProtocolAdapter {
public:
  MbedoEspNowGateway();
  ~MbedoEspNowGateway() override;

  const char* name() const override { return "esp-now"; }
  bool begin(MbedoConnect& client) override;
  void loop(MbedoConnect& client) override;
  bool handleCommand(const char* key, JsonVariantConst value) override;

  bool addPeer(const uint8_t mac[6], const char* alias = nullptr, uint8_t channel = 0);
  bool bindCommandPeer(const char* commandKey, const uint8_t mac[6]);
  bool bindCommandAlias(const char* commandKey, const char* alias);

  bool sendToPeer(const uint8_t mac[6], const char* payload);
  bool sendToAlias(const char* alias, const char* payload);

  void setPrefixWithAlias(bool enabled);
  uint32_t getRxPacketCount() const { return _rxTotal; }
  uint32_t getTxPacketCount() const { return _txTotal; }

  static bool parseMac(const char* macStr, uint8_t outMac[6]);

private:
  struct PeerEntry {
    uint8_t mac[6];
    uint8_t channel;
    String alias;
  };

  struct CommandRoute {
    String key;
    uint8_t mac[6];
  };

  struct RxFrame {
    uint8_t mac[6];
    uint8_t len;
    uint8_t data[250];
  };

  PeerEntry _peers[MBEDO_ESPNOW_MAX_PEERS];
  uint8_t _peerCount;
  CommandRoute _routes[MBEDO_MAX_COMMAND_HANDLERS];
  uint8_t _routeCount;

  RxFrame _rxRing[MBEDO_ESPNOW_QUEUE_SIZE];
  volatile uint8_t _rxHead;
  volatile uint8_t _rxTail;
  volatile uint8_t _rxCount;

  bool _initialized;
  bool _prefixWithAlias;
  uint32_t _rxTotal;
  uint32_t _txTotal;

#if defined(ESP32)
  portMUX_TYPE _mux;
  #if defined(ESP_IDF_VERSION_MAJOR) && ESP_IDF_VERSION_MAJOR >= 5
  static void onRecvStatic(const esp_now_recv_info_t* info, const uint8_t* data, int len);
  #else
  static void onRecvStatic(const uint8_t* mac, const uint8_t* data, int len);
  #endif
#else
  static void onRecvStatic(u8* mac, u8* data, u8 len);
#endif

  static MbedoEspNowGateway* _instance;

  void enqueueFromCallback(const uint8_t* mac, const uint8_t* data, int len);
  bool registerOsPeer(const uint8_t mac[6], uint8_t channel);
  const PeerEntry* findPeerByMac(const uint8_t mac[6]) const;
  const PeerEntry* findPeerByAlias(const char* alias) const;
};

#endif
