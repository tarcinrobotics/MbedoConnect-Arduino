#include "MbedoEspNow.h"

#if defined(ESP32) || defined(ESP8266)

MbedoEspNowGateway* MbedoEspNowGateway::_instance = nullptr;

MbedoEspNowGateway::MbedoEspNowGateway()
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

MbedoEspNowGateway::~MbedoEspNowGateway() {
  if (_instance == this) {
    _instance = nullptr;
  }
}

void MbedoEspNowGateway::setPrefixWithAlias(bool enabled) {
  _prefixWithAlias = enabled;
}

bool MbedoEspNowGateway::parseMac(const char* macStr, uint8_t outMac[6]) {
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

const MbedoEspNowGateway::PeerEntry* MbedoEspNowGateway::findPeerByMac(const uint8_t mac[6]) const {
  if (!mac) return nullptr;
  for (uint8_t i = 0; i < _peerCount; i++) {
    if (memcmp(_peers[i].mac, mac, 6) == 0) {
      return &_peers[i];
    }
  }
  return nullptr;
}

const MbedoEspNowGateway::PeerEntry* MbedoEspNowGateway::findPeerByAlias(const char* alias) const {
  if (!alias || strlen(alias) == 0) return nullptr;
  for (uint8_t i = 0; i < _peerCount; i++) {
    if (_peers[i].alias == alias) {
      return &_peers[i];
    }
  }
  return nullptr;
}

bool MbedoEspNowGateway::registerOsPeer(const uint8_t mac[6], uint8_t channel) {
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

bool MbedoEspNowGateway::addPeer(const uint8_t mac[6], const char* alias, uint8_t channel) {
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

bool MbedoEspNowGateway::bindCommandPeer(const char* commandKey, const uint8_t mac[6]) {
  if (!commandKey || strlen(commandKey) == 0 || !mac || _routeCount >= MBEDO_MAX_COMMAND_HANDLERS) {
    return false;
  }
  CommandRoute& r = _routes[_routeCount++];
  r.key = commandKey;
  memcpy(r.mac, mac, 6);
  return true;
}

bool MbedoEspNowGateway::bindCommandAlias(const char* commandKey, const char* alias) {
  const PeerEntry* peer = findPeerByAlias(alias);
  if (!peer) return false;
  return bindCommandPeer(commandKey, peer->mac);
}

#if defined(ESP32)
  #if defined(ESP_IDF_VERSION_MAJOR) && ESP_IDF_VERSION_MAJOR >= 5
void MbedoEspNowGateway::onRecvStatic(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  if (_instance && info) {
    _instance->enqueueFromCallback(info->src_addr, data, len);
  }
}
  #else
void MbedoEspNowGateway::onRecvStatic(const uint8_t* mac, const uint8_t* data, int len) {
  if (_instance) {
    _instance->enqueueFromCallback(mac, data, len);
  }
}
  #endif
#else
void MbedoEspNowGateway::onRecvStatic(u8* mac, u8* data, u8 len) {
  if (_instance) {
    _instance->enqueueFromCallback(mac, data, static_cast<int>(len));
  }
}
#endif

void MbedoEspNowGateway::enqueueFromCallback(const uint8_t* mac, const uint8_t* data, int len) {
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

bool MbedoEspNowGateway::begin(MbedoConnect& client) {
  (void)client;
  if (_initialized) return true;

#if defined(ESP32) || defined(ESP8266)
  if (WiFi.getMode() == WIFI_OFF) {
    WiFi.mode(WIFI_STA);
  }
#endif

  _instance = this;
#if defined(ESP32)
  if (esp_now_init() != ESP_OK) {
    Serial.println("[MbedoEspNow] esp_now_init failed.");
    return false;
  }
  esp_now_register_recv_cb(onRecvStatic);
#else
  if (esp_now_init() != 0) {
    Serial.println("[MbedoEspNow] esp_now_init failed.");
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

void MbedoEspNowGateway::loop(MbedoConnect& client) {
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

bool MbedoEspNowGateway::sendToPeer(const uint8_t mac[6], const char* payload) {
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

bool MbedoEspNowGateway::sendToAlias(const char* alias, const char* payload) {
  const PeerEntry* peer = findPeerByAlias(alias);
  if (!peer) return false;
  return sendToPeer(peer->mac, payload);
}

bool MbedoEspNowGateway::handleCommand(const char* key, JsonVariantConst value) {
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
