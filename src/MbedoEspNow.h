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
 * Header-only zero-dependency ESP-NOW local mesh gateway adapter for ESP32 & ESP8266.
 * Receives JSON telemetry packets from battery/edge ESP-NOW nodes into Mbedo.send()
 * and forwards bound cloud commands back down to peer MAC addresses.
 */
class MbedoEspNowGateway : public IMbedoProtocolAdapter {
public:
  inline MbedoEspNowGateway();
  inline ~MbedoEspNowGateway() override;

  const char* name() const override { return "esp-now"; }
  inline bool begin(MbedoConnect& client) override;
  inline void loop(MbedoConnect& client) override;
  inline bool handleCommand(const char* key, JsonVariantConst value) override;

  inline bool addPeer(const uint8_t mac[6], const char* alias = nullptr, uint8_t channel = 0);
  inline bool bindCommandPeer(const char* commandKey, const uint8_t mac[6]);
  inline bool bindCommandAlias(const char* commandKey, const char* alias);

  inline bool sendToPeer(const uint8_t mac[6], const char* payload);
  inline bool sendToAlias(const char* alias, const char* payload);

  inline void setPrefixWithAlias(bool enabled);
  uint32_t getRxPacketCount() const { return _rxTotal; }
  uint32_t getTxPacketCount() const { return _txTotal; }

  static inline bool parseMac(const char* macStr, uint8_t outMac[6]);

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
  static inline void onRecvStatic(const esp_now_recv_info_t* info, const uint8_t* data, int len);
  #else
  static inline void onRecvStatic(const uint8_t* mac, const uint8_t* data, int len);
  #endif
#else
  static inline void onRecvStatic(u8* mac, u8* data, u8 len);
#endif

  static inline MbedoEspNowGateway*& instanceRef() {
    static MbedoEspNowGateway* inst = nullptr;
    return inst;
  }

  inline void enqueueFromCallback(const uint8_t* mac, const uint8_t* data, int len);
  inline bool registerOsPeer(const uint8_t mac[6], uint8_t channel);
  inline const PeerEntry* findPeerByMac(const uint8_t mac[6]) const;
  inline const PeerEntry* findPeerByAlias(const char* alias) const;
};

inline MbedoEspNowGateway::MbedoEspNowGateway()
  : _peerCount(0),
    _routeCount(0),
    _rxHead(0),
    _rxTail(0),
    _rxCount(0),
    _initialized(false),
    _prefixWithAlias(false),
    _rxTotal(0),
    _txTotal(0)
#if defined(ESP32)
    , _mux(portMUX_INITIALIZER_UNLOCKED)
#endif
{}

inline MbedoEspNowGateway::~MbedoEspNowGateway() {
  if (instanceRef() == this) {
    instanceRef() = nullptr;
  }
}

inline void MbedoEspNowGateway::setPrefixWithAlias(bool enabled) {
  _prefixWithAlias = enabled;
}

inline bool MbedoEspNowGateway::parseMac(const char* macStr, uint8_t outMac[6]) {
  if (!macStr || !outMac) return false;
  unsigned int bytes[6] = {0};
  if (sscanf(macStr, "%x:%x:%x:%x:%x:%x",
             &bytes[0], &bytes[1], &bytes[2],
             &bytes[3], &bytes[4], &bytes[5]) != 6) {
    return false;
  }
  for (int i = 0; i < 6; i++) {
    outMac[i] = static_cast<uint8_t>(bytes[i] & 0xFF);
  }
  return true;
}

inline const MbedoEspNowGateway::PeerEntry* MbedoEspNowGateway::findPeerByMac(const uint8_t mac[6]) const {
  if (!mac) return nullptr;
  for (uint8_t i = 0; i < _peerCount; i++) {
    if (memcmp(_peers[i].mac, mac, 6) == 0) {
      return &_peers[i];
    }
  }
  return nullptr;
}

inline const MbedoEspNowGateway::PeerEntry* MbedoEspNowGateway::findPeerByAlias(const char* alias) const {
  if (!alias || strlen(alias) == 0) return nullptr;
  for (uint8_t i = 0; i < _peerCount; i++) {
    if (_peers[i].alias == alias) {
      return &_peers[i];
    }
  }
  return nullptr;
}

inline bool MbedoEspNowGateway::registerOsPeer(const uint8_t mac[6], uint8_t channel) {
  if (!_initialized) return true;
#if defined(ESP32)
  if (esp_now_is_peer_exist(mac)) return true;
  esp_now_peer_info_t info{};
  memcpy(info.peer_addr, mac, 6);
  info.channel = channel;
  info.ifidx = WIFI_IF_STA;
  info.encrypt = false;
  return esp_now_add_peer(&info) == ESP_OK;
#else
  uint8_t* m = const_cast<uint8_t*>(mac);
  if (esp_now_is_peer_exist(m)) return true;
  return esp_now_add_peer(m, ESP_NOW_ROLE_COMBO, channel, nullptr, 0) == 0;
#endif
}

inline bool MbedoEspNowGateway::addPeer(const uint8_t mac[6], const char* alias, uint8_t channel) {
  if (!mac) return false;
  for (uint8_t i = 0; i < _peerCount; i++) {
    if (memcmp(_peers[i].mac, mac, 6) == 0) {
      if (alias) _peers[i].alias = alias;
      _peers[i].channel = channel;
      return registerOsPeer(mac, channel);
    }
  }
  if (_peerCount >= MBEDO_ESPNOW_MAX_PEERS) return false;
  PeerEntry& p = _peers[_peerCount++];
  memcpy(p.mac, mac, 6);
  p.channel = channel;
  p.alias = alias ? alias : "";
  return registerOsPeer(mac, channel);
}

inline bool MbedoEspNowGateway::bindCommandPeer(const char* commandKey, const uint8_t mac[6]) {
  if (!commandKey || strlen(commandKey) == 0 || !mac || _routeCount >= MBEDO_MAX_COMMAND_HANDLERS) {
    return false;
  }
  CommandRoute& r = _routes[_routeCount++];
  r.key = commandKey;
  memcpy(r.mac, mac, 6);
  return true;
}

inline bool MbedoEspNowGateway::bindCommandAlias(const char* commandKey, const char* alias) {
  const PeerEntry* peer = findPeerByAlias(alias);
  if (!peer) return false;
  return bindCommandPeer(commandKey, peer->mac);
}

#if defined(ESP32)
  #if defined(ESP_IDF_VERSION_MAJOR) && ESP_IDF_VERSION_MAJOR >= 5
inline void MbedoEspNowGateway::onRecvStatic(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (instanceRef() && info) {
    instanceRef()->enqueueFromCallback(info->src_addr, data, len);
  }
}
  #else
inline void MbedoEspNowGateway::onRecvStatic(const uint8_t* mac, const uint8_t* data, int len) {
  if (instanceRef()) {
    instanceRef()->enqueueFromCallback(mac, data, len);
  }
}
  #endif
#else
inline void MbedoEspNowGateway::onRecvStatic(u8* mac, u8* data, u8 len) {
  if (instanceRef()) {
    instanceRef()->enqueueFromCallback(mac, data, static_cast<int>(len));
  }
}
#endif

inline void MbedoEspNowGateway::enqueueFromCallback(const uint8_t* mac, const uint8_t* data, int len) {
  if (!mac || !data || len <= 0) return;
  size_t copyLen = static_cast<size_t>(len);
  if (copyLen > sizeof(_rxRing[0].data)) {
    copyLen = sizeof(_rxRing[0].data);
  }

#if defined(ESP32)
  portENTER_CRITICAL(&_mux);
#else
  noInterrupts();
#endif

  if (_rxCount >= MBEDO_ESPNOW_QUEUE_SIZE) {
    _rxHead = (_rxHead + 1) % MBEDO_ESPNOW_QUEUE_SIZE;
    _rxCount--;
  }
  RxFrame& slot = _rxRing[_rxTail];
  memcpy(slot.mac, mac, 6);
  slot.len = static_cast<uint8_t>(copyLen);
  memcpy(slot.data, data, copyLen);
  _rxTail = (_rxTail + 1) % MBEDO_ESPNOW_QUEUE_SIZE;
  _rxCount++;
  _rxTotal++;

#if defined(ESP32)
  portEXIT_CRITICAL(&_mux);
#else
  interrupts();
#endif
}

inline bool MbedoEspNowGateway::begin(MbedoConnect& client) {
  (void)client;
  if (_initialized) return true;

#if defined(ESP32) || defined(ESP8266)
  if (WiFi.getMode() == WIFI_OFF) {
    WiFi.mode(WIFI_STA);
  }
#endif

  instanceRef() = this;
#if defined(ESP32)
  if (esp_now_init() != ESP_OK) {
    Serial.println(F("[MbedoEspNow] esp_now_init failed."));
    return false;
  }
  esp_now_register_recv_cb(onRecvStatic);
#else
  if (esp_now_init() != 0) {
    Serial.println(F("[MbedoEspNow] esp_now_init failed."));
    return false;
  }
  esp_now_set_self_role(ESP_NOW_ROLE_COMBO);
  esp_now_register_recv_cb(onRecvStatic);
#endif

  _initialized = true;
  for (uint8_t i = 0; i < _peerCount; i++) {
    registerOsPeer(_peers[i].mac, _peers[i].channel);
  }
  return true;
}

inline void MbedoEspNowGateway::loop(MbedoConnect& client) {
  if (!_initialized) return;

  while (true) {
    RxFrame frame;
    bool hasFrame = false;

#if defined(ESP32)
    portENTER_CRITICAL(&_mux);
#else
    noInterrupts();
#endif
    if (_rxCount > 0) {
      frame = _rxRing[_rxHead];
      _rxHead = (_rxHead + 1) % MBEDO_ESPNOW_QUEUE_SIZE;
      _rxCount--;
      hasFrame = true;
    }
#if defined(ESP32)
    portEXIT_CRITICAL(&_mux);
#else
    interrupts();
#endif

    if (!hasFrame) break;

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<384> doc;
#endif
    if (deserializeJson(doc, frame.data, frame.len)) {
      continue;
    }

    if (!doc.is<JsonObjectConst>()) continue;
    const PeerEntry* peer = findPeerByMac(frame.mac);
    String prefix = (_prefixWithAlias && peer && peer->alias.length() > 0)
      ? (peer->alias + "_")
      : String();

    for (JsonPairConst kv : doc.as<JsonObjectConst>()) {
      String outKey = prefix.length() > 0 ? (prefix + kv.key().c_str()) : String(kv.key().c_str());
      JsonVariantConst v = kv.value();
      if (v.is<bool>()) {
        client.set(outKey.c_str(), v.as<bool>());
      } else if (v.is<long>() || v.is<int>()) {
        client.set(outKey.c_str(), v.as<long>());
      } else if (v.is<double>() || v.is<float>()) {
        client.set(outKey.c_str(), v.as<double>());
      } else if (v.is<const char*>()) {
        client.set(outKey.c_str(), v.as<const char*>());
      }
    }
  }
}

inline bool MbedoEspNowGateway::sendToPeer(const uint8_t mac[6], const char* payload) {
  if (!_initialized || !mac || !payload) return false;
  size_t len = strlen(payload);
  if (len == 0 || len > 250) return false;

  registerOsPeer(mac, 0);
#if defined(ESP32)
  bool ok = (esp_now_send(mac, reinterpret_cast<const uint8_t*>(payload), len) == ESP_OK);
#else
  bool ok = (esp_now_send(const_cast<uint8_t*>(mac),
                          reinterpret_cast<uint8_t*>(const_cast<char*>(payload)),
                          static_cast<int>(len)) == 0);
#endif
  if (ok) _txTotal++;
  return ok;
}

inline bool MbedoEspNowGateway::sendToAlias(const char* alias, const char* payload) {
  const PeerEntry* peer = findPeerByAlias(alias);
  if (!peer) return false;
  return sendToPeer(peer->mac, payload);
}

inline bool MbedoEspNowGateway::handleCommand(const char* key, JsonVariantConst value) {
  if (!key || !_initialized) return false;
  bool matched = false;
  for (uint8_t i = 0; i < _routeCount; i++) {
    if (_routes[i].key != key) continue;
    matched = true;

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<192> doc;
#endif
    doc[key] = value;
    String json;
    serializeJson(doc, json);
    sendToPeer(_routes[i].mac, json.c_str());
  }
  return matched;
}

#endif
