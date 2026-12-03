#pragma once

#include <Arduino.h>
#include "MbedoConfig.h"
#include "MbedoConnect.h"
#include "MbedoAdapter.h"
#include "MbedoTransport.h"

#if defined(__has_include)
  #if __has_include(<LoRa.h>)
    #include <LoRa.h>
    #define MBEDO_HAS_LORA_SPI_LIB 1
  #endif
#endif

#ifndef MBEDO_HAS_LORA_SPI_LIB
  #define MBEDO_HAS_LORA_SPI_LIB 0
#endif

/**
 * Abstract LoRa / LoRaWAN packet radio interface so MbedoLoraGateway and
 * MbedoLoraTransport work identically with UART AT modems (RYLR998 / LoRa-E5),
 * SX127x SPI (<LoRa.h>), or RadioLib / SX1262 callbacks.
 */
class IMbedoLoraLink {
public:
  virtual ~IMbedoLoraLink() {}
  virtual bool begin() = 0;
  virtual void loop() {}
  virtual bool sendPacket(const char* targetId, const uint8_t* data, size_t len) = 0;
  virtual int receivePacket(
    char* outSourceId,
    size_t maxSourceLen,
    uint8_t* outBuf,
    size_t maxLen,
    int& outRssi,
    float& outSnr
  ) = 0;
};

enum MbedoLoraAtType : uint8_t {
  MBEDO_LORA_RYLR = 0,       // Reyax RYLR896 / RYLR998 (+RCV=addr,len,data,rssi,snr)
  MBEDO_LORA_LORAWAN_E5      // Seeed LoRa-E5 / AT+MSGHEX / +MSG: RX: "..."
};

/**
 * Zero-dependency UART AT-command LoRa / LoRaWAN link over HardwareSerial or SoftwareSerial.
 */
class MbedoLoraAtLink : public IMbedoLoraLink {
public:
  inline explicit MbedoLoraAtLink(Stream& serial, MbedoLoraAtType type = MBEDO_LORA_RYLR);

  inline bool begin() override;
  inline void loop() override;
  inline bool sendPacket(const char* targetId, const uint8_t* data, size_t len) override;
  inline int receivePacket(
    char* outSourceId,
    size_t maxSourceLen,
    uint8_t* outBuf,
    size_t maxLen,
    int& outRssi,
    float& outSnr
  ) override;

  inline void setDefaultTarget(const char* targetId);
  inline void setCommandTimeout(uint16_t timeoutMs);

private:
  Stream& _serial;
  MbedoLoraAtType _type;
  String _defaultTarget;
  uint16_t _timeoutMs;
  String _rxLine;

  struct RxPacket {
    char sourceId[16];
    uint8_t len;
    uint8_t data[224];
    int rssi;
    float snr;
  };

  RxPacket _rxRing[MBEDO_LORA_QUEUE_SIZE];
  uint8_t _rxHead;
  uint8_t _rxTail;
  uint8_t _rxCount;

  inline void enqueueRx(const char* src, const uint8_t* data, size_t len, int rssi, float snr);
  inline void parseLine(const String& line);
  static inline int hexNibble(char c);
};

inline MbedoLoraAtLink::MbedoLoraAtLink(Stream& serial, MbedoLoraAtType type)
  : _serial(serial),
    _type(type),
    _defaultTarget("0"),
    _timeoutMs(1500),
    _rxHead(0),
    _rxTail(0),
    _rxCount(0) {
  _rxLine.reserve(256);
}

inline void MbedoLoraAtLink::setDefaultTarget(const char* targetId) {
  if (targetId && strlen(targetId) > 0) {
    _defaultTarget = targetId;
  }
}

inline void MbedoLoraAtLink::setCommandTimeout(uint16_t timeoutMs) {
  _timeoutMs = timeoutMs >= 200 ? timeoutMs : 200;
}

inline bool MbedoLoraAtLink::begin() {
  _serial.println(F("AT"));
  unsigned long start = millis();
  String resp;
  while (millis() - start < _timeoutMs) {
    while (_serial.available() > 0) {
      int ch = _serial.read();
      if (ch < 0) break;
      if (ch == '\n') {
        resp.trim();
        if (resp.indexOf(F("OK")) >= 0 || resp.indexOf(F("+AT:")) >= 0) {
          return true;
        }
        resp = "";
      } else if (ch != '\r') {
        resp += static_cast<char>(ch);
      }
    }
    delay(2);
  }
  return true;
}

inline int MbedoLoraAtLink::hexNibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
  if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
  return -1;
}

inline void MbedoLoraAtLink::enqueueRx(const char* src, const uint8_t* data, size_t len, int rssi, float snr) {
  if (!data || len == 0) return;
  if (_rxCount >= MBEDO_LORA_QUEUE_SIZE) {
    _rxHead = (_rxHead + 1) % MBEDO_LORA_QUEUE_SIZE;
    _rxCount--;
  }
  RxPacket& slot = _rxRing[_rxTail];
  memset(slot.sourceId, 0, sizeof(slot.sourceId));
  if (src) {
    strncpy(slot.sourceId, src, sizeof(slot.sourceId) - 1);
  }
  size_t copyLen = len > sizeof(slot.data) ? sizeof(slot.data) : len;
  memcpy(slot.data, data, copyLen);
  slot.len = static_cast<uint8_t>(copyLen);
  slot.rssi = rssi;
  slot.snr = snr;
  _rxTail = (_rxTail + 1) % MBEDO_LORA_QUEUE_SIZE;
  _rxCount++;
}

inline void MbedoLoraAtLink::parseLine(const String& line) {
  if (_type == MBEDO_LORA_RYLR && line.startsWith(F("+RCV="))) {
    // Format: +RCV=<Address>,<Length>,<Data>,<RSSI>,<SNR>
    String body = line.substring(5);
    int c1 = body.indexOf(',');
    if (c1 < 0) return;
    int c2 = body.indexOf(',', c1 + 1);
    if (c2 < 0) return;

    String addr = body.substring(0, c1);
    int declaredLen = body.substring(c1 + 1, c2).toInt();
    if (declaredLen <= 0) return;

    int payloadStart = c2 + 1;
    if (payloadStart + declaredLen > static_cast<int>(body.length())) return;
    String payload = body.substring(payloadStart, payloadStart + declaredLen);

    int rssi = 0;
    float snr = 0.0f;
    int c3 = body.indexOf(',', payloadStart + declaredLen);
    if (c3 >= 0) {
      int c4 = body.indexOf(',', c3 + 1);
      if (c4 >= 0) {
        rssi = body.substring(c3 + 1, c4).toInt();
        snr = body.substring(c4 + 1).toFloat();
      } else {
        rssi = body.substring(c3 + 1).toInt();
      }
    }
    enqueueRx(addr.c_str(), reinterpret_cast<const uint8_t*>(payload.c_str()), payload.length(), rssi, snr);
    return;
  }

  if (_type == MBEDO_LORA_LORAWAN_E5) {
    int rxIdx = line.indexOf(F("RX: \""));
    if (rxIdx >= 0) {
      int start = rxIdx + 5;
      int end = line.indexOf('"', start);
      if (end > start) {
        String hexStr = line.substring(start, end);
        hexStr.replace(" ", "");
        uint8_t decoded[112];
        size_t outLen = 0;
        for (int i = 0; i + 1 < static_cast<int>(hexStr.length()) && outLen < sizeof(decoded); i += 2) {
          int hi = hexNibble(hexStr[i]);
          int lo = hexNibble(hexStr[i + 1]);
          if (hi >= 0 && lo >= 0) {
            decoded[outLen++] = static_cast<uint8_t>((hi << 4) | lo);
          }
        }
        if (outLen > 0) {
          enqueueRx("gateway", decoded, outLen, 0, 0.0f);
        }
      }
    }
  }
}

inline void MbedoLoraAtLink::loop() {
  while (_serial.available() > 0) {
    int ch = _serial.read();
    if (ch < 0) break;
    if (ch == '\r') continue;
    if (ch == '\n') {
      _rxLine.trim();
      if (_rxLine.length() > 0) {
        parseLine(_rxLine);
      }
      _rxLine = "";
      continue;
    }
    if (_rxLine.length() < 280) {
      _rxLine += static_cast<char>(ch);
    }
  }
}

inline bool MbedoLoraAtLink::sendPacket(const char* targetId, const uint8_t* data, size_t len) {
  if (!data || len == 0 || len > 224) return false;
  if (_type == MBEDO_LORA_RYLR) {
    const char* dest = (targetId && strlen(targetId) > 0) ? targetId : _defaultTarget.c_str();
    _serial.print(F("AT+SEND="));
    _serial.print(dest);
    _serial.print(',');
    _serial.print(static_cast<unsigned long>(len));
    _serial.print(',');
    _serial.write(data, len);
    _serial.print(F("\r\n"));
    return true;
  }

  // MBEDO_LORA_LORAWAN_E5
  _serial.print(F("AT+MSGHEX=\""));
  static const char HEX_DIGITS[] = "0123456789ABCDEF";
  for (size_t i = 0; i < len; i++) {
    _serial.print(HEX_DIGITS[(data[i] >> 4) & 0x0F]);
    _serial.print(HEX_DIGITS[data[i] & 0x0F]);
  }
  _serial.print(F("\"\r\n"));
  return true;
}

inline int MbedoLoraAtLink::receivePacket(
  char* outSourceId,
  size_t maxSourceLen,
  uint8_t* outBuf,
  size_t maxLen,
  int& outRssi,
  float& outSnr
) {
  if (_rxCount == 0 || !outBuf || maxLen == 0) return 0;
  const RxPacket& slot = _rxRing[_rxHead];
  if (outSourceId && maxSourceLen > 0) {
    strncpy(outSourceId, slot.sourceId, maxSourceLen - 1);
    outSourceId[maxSourceLen - 1] = '\0';
  }
  size_t copyLen = slot.len > maxLen ? maxLen : slot.len;
  memcpy(outBuf, slot.data, copyLen);
  outRssi = slot.rssi;
  outSnr = slot.snr;
  _rxHead = (_rxHead + 1) % MBEDO_LORA_QUEUE_SIZE;
  _rxCount--;
  return static_cast<int>(copyLen);
}

#if MBEDO_HAS_LORA_SPI_LIB
/**
 * Optional SX1276/SX1278 SPI LoRa link wrapper when <LoRa.h> (sandeepmistry/arduino-LoRa) is installed.
 */
class MbedoLoraSpiLink : public IMbedoLoraLink {
public:
  inline explicit MbedoLoraSpiLink(long frequencyHz = 868E6, int ssPin = -1, int rstPin = -1, int dio0Pin = -1);

  inline bool begin() override;
  inline bool sendPacket(const char* targetId, const uint8_t* data, size_t len) override;
  inline int receivePacket(
    char* outSourceId,
    size_t maxSourceLen,
    uint8_t* outBuf,
    size_t maxLen,
    int& outRssi,
    float& outSnr
  ) override;

private:
  long _frequencyHz;
  int _ssPin;
  int _rstPin;
  int _dio0Pin;
};

inline MbedoLoraSpiLink::MbedoLoraSpiLink(long frequencyHz, int ssPin, int rstPin, int dio0Pin)
  : _frequencyHz(frequencyHz), _ssPin(ssPin), _rstPin(rstPin), _dio0Pin(dio0Pin) {}

inline bool MbedoLoraSpiLink::begin() {
  if (_ssPin >= 0) {
    LoRa.setPins(_ssPin, _rstPin, _dio0Pin);
  }
  return LoRa.begin(_frequencyHz) != 0;
}

inline bool MbedoLoraSpiLink::sendPacket(const char* targetId, const uint8_t* data, size_t len) {
  (void)targetId;
  if (!data || len == 0 || len > 250) return false;
  if (!LoRa.beginPacket()) return false;
  LoRa.write(data, len);
  return LoRa.endPacket() != 0;
}

inline int MbedoLoraSpiLink::receivePacket(
  char* outSourceId,
  size_t maxSourceLen,
  uint8_t* outBuf,
  size_t maxLen,
  int& outRssi,
  float& outSnr
) {
  int packetSize = LoRa.parsePacket();
  if (packetSize <= 0) return 0;
  if (outSourceId && maxSourceLen > 0) {
    strncpy(outSourceId, "lora", maxSourceLen - 1);
    outSourceId[maxSourceLen - 1] = '\0';
  }
  size_t idx = 0;
  while (LoRa.available() && idx < maxLen) {
    outBuf[idx++] = static_cast<uint8_t>(LoRa.read());
  }
  while (LoRa.available()) {
    LoRa.read();
  }
  outRssi = LoRa.packetRssi();
  outSnr = LoRa.packetSnr();
  return static_cast<int>(idx);
}
#endif

typedef bool (*MbedoLoraSendCallback)(const char* targetId, const uint8_t* data, size_t len);
typedef int (*MbedoLoraRecvCallback)(char* outSourceId, size_t maxSourceLen, uint8_t* outBuf, size_t maxLen, int& outRssi, float& outSnr);

/**
 * Callback-based LoRa link for RadioLib / SX1262 / custom radio drivers.
 */
class MbedoLoraCallbackLink : public IMbedoLoraLink {
public:
  inline MbedoLoraCallbackLink(MbedoLoraSendCallback sendCb, MbedoLoraRecvCallback recvCb);
  bool begin() override { return _sendCb != nullptr && _recvCb != nullptr; }
  bool sendPacket(const char* targetId, const uint8_t* data, size_t len) override {
    return _sendCb ? _sendCb(targetId, data, len) : false;
  }
  int receivePacket(char* outSourceId, size_t maxSourceLen, uint8_t* outBuf, size_t maxLen, int& outRssi, float& outSnr) override {
    return _recvCb ? _recvCb(outSourceId, maxSourceLen, outBuf, maxLen, outRssi, outSnr) : 0;
  }
private:
  MbedoLoraSendCallback _sendCb;
  MbedoLoraRecvCallback _recvCb;
};

inline MbedoLoraCallbackLink::MbedoLoraCallbackLink(MbedoLoraSendCallback sendCb, MbedoLoraRecvCallback recvCb)
  : _sendCb(sendCb), _recvCb(recvCb) {}

/**
 * Southbound LoRa Gateway adapter: receives JSON packets from field LoRa nodes,
 * merges them into MbedoConnect telemetry (with optional alias prefix + RSSI/SNR),
 * and routes cloud commands back down to LoRa node IDs.
 */
class MbedoLoraGateway : public IMbedoProtocolAdapter {
public:
  inline explicit MbedoLoraGateway(IMbedoLoraLink& link);

  const char* name() const override { return "lora-gateway"; }
  inline bool begin(MbedoConnect& client) override;
  inline void loop(MbedoConnect& client) override;
  inline bool handleCommand(const char* key, JsonVariantConst value) override;

  inline bool addNode(const char* nodeId, const char* alias = nullptr);
  inline bool bindCommandNode(const char* commandKey, const char* nodeId);
  inline bool bindCommandAlias(const char* commandKey, const char* alias);
  inline bool sendToNode(const char* nodeId, const char* payload);
  inline bool sendToAlias(const char* alias, const char* payload);

  inline void setPrefixWithAlias(bool enabled);
  inline void setIncludeRadioMetrics(bool enabled);
  uint32_t getRxPacketCount() const { return _rxTotal; }
  uint32_t getTxPacketCount() const { return _txTotal; }

private:
  struct NodeEntry {
    String nodeId;
    String alias;
  };
  struct CommandRoute {
    String key;
    String nodeId;
  };

  IMbedoLoraLink& _link;
  NodeEntry _nodes[MBEDO_LORA_MAX_PEERS];
  uint8_t _nodeCount;
  CommandRoute _routes[MBEDO_MAX_COMMAND_HANDLERS];
  uint8_t _routeCount;
  bool _initialized;
  bool _prefixWithAlias;
  bool _includeMetrics;
  uint32_t _rxTotal;
  uint32_t _txTotal;

  inline const NodeEntry* findNodeById(const char* nodeId) const;
  inline const NodeEntry* findNodeByAlias(const char* alias) const;
};

inline MbedoLoraGateway::MbedoLoraGateway(IMbedoLoraLink& link)
  : _link(link),
    _nodeCount(0),
    _routeCount(0),
    _initialized(false),
    _prefixWithAlias(false),
    _includeMetrics(true),
    _rxTotal(0),
    _txTotal(0) {}

inline void MbedoLoraGateway::setPrefixWithAlias(bool enabled) {
  _prefixWithAlias = enabled;
}

inline void MbedoLoraGateway::setIncludeRadioMetrics(bool enabled) {
  _includeMetrics = enabled;
}

inline const MbedoLoraGateway::NodeEntry* MbedoLoraGateway::findNodeById(const char* nodeId) const {
  if (!nodeId || strlen(nodeId) == 0) return nullptr;
  for (uint8_t i = 0; i < _nodeCount; i++) {
    if (_nodes[i].nodeId == nodeId) return &_nodes[i];
  }
  return nullptr;
}

inline const MbedoLoraGateway::NodeEntry* MbedoLoraGateway::findNodeByAlias(const char* alias) const {
  if (!alias || strlen(alias) == 0) return nullptr;
  for (uint8_t i = 0; i < _nodeCount; i++) {
    if (_nodes[i].alias == alias) return &_nodes[i];
  }
  return nullptr;
}

inline bool MbedoLoraGateway::addNode(const char* nodeId, const char* alias) {
  if (!nodeId || strlen(nodeId) == 0) return false;
  for (uint8_t i = 0; i < _nodeCount; i++) {
    if (_nodes[i].nodeId == nodeId) {
      if (alias) _nodes[i].alias = alias;
      return true;
    }
  }
  if (_nodeCount >= MBEDO_LORA_MAX_PEERS) return false;
  _nodes[_nodeCount].nodeId = nodeId;
  _nodes[_nodeCount].alias = alias ? alias : "";
  _nodeCount++;
  return true;
}

inline bool MbedoLoraGateway::bindCommandNode(const char* commandKey, const char* nodeId) {
  if (!commandKey || strlen(commandKey) == 0 || !nodeId || strlen(nodeId) == 0 ||
      _routeCount >= MBEDO_MAX_COMMAND_HANDLERS) {
    return false;
  }
  _routes[_routeCount].key = commandKey;
  _routes[_routeCount].nodeId = nodeId;
  _routeCount++;
  return true;
}

inline bool MbedoLoraGateway::bindCommandAlias(const char* commandKey, const char* alias) {
  const NodeEntry* node = findNodeByAlias(alias);
  if (!node) return false;
  return bindCommandNode(commandKey, node->nodeId.c_str());
}

inline bool MbedoLoraGateway::begin(MbedoConnect& client) {
  (void)client;
  if (_initialized) return true;
  _initialized = _link.begin();
  return _initialized;
}

inline void MbedoLoraGateway::loop(MbedoConnect& client) {
  if (!_initialized) return;
  _link.loop();

  char srcId[16] = {0};
  uint8_t buf[225];
  int rssi = 0;
  float snr = 0.0f;

  while (true) {
    int n = _link.receivePacket(srcId, sizeof(srcId), buf, sizeof(buf) - 1, rssi, snr);
    if (n <= 0) break;
    buf[n] = '\0';
    _rxTotal++;

#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<384> doc;
#endif
    if (deserializeJson(doc, buf, static_cast<size_t>(n)) || !doc.is<JsonObjectConst>()) {
      continue;
    }

    const char* explicitSrc = doc["id"] | doc["node"] | srcId;
    const NodeEntry* node = findNodeById(explicitSrc);
    String prefix;
    if (_prefixWithAlias) {
      if (node && node->alias.length() > 0) {
        prefix = node->alias + "_";
      } else if (explicitSrc && strlen(explicitSrc) > 0) {
        prefix = String(explicitSrc) + "_";
      }
    }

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

    if (_includeMetrics && rssi != 0) {
      String rssiKey = prefix + F("lora_rssi");
      String snrKey = prefix + F("lora_snr");
      client.set(rssiKey.c_str(), rssi);
      client.set(snrKey.c_str(), snr);
    }
  }
}

inline bool MbedoLoraGateway::sendToNode(const char* nodeId, const char* payload) {
  if (!_initialized || !payload) return false;
  size_t len = strlen(payload);
  if (len == 0 || len > 224) return false;
  bool ok = _link.sendPacket(nodeId, reinterpret_cast<const uint8_t*>(payload), len);
  if (ok) _txTotal++;
  return ok;
}

inline bool MbedoLoraGateway::sendToAlias(const char* alias, const char* payload) {
  const NodeEntry* node = findNodeByAlias(alias);
  if (!node) return false;
  return sendToNode(node->nodeId.c_str(), payload);
}

inline bool MbedoLoraGateway::handleCommand(const char* key, JsonVariantConst value) {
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
    sendToNode(_routes[i].nodeId.c_str(), json.c_str());
  }
  return matched;
}

/**
 * Northbound LoRa / LoRaWAN transport for remote sensor/actuator nodes without Wi-Fi.
 * Sends Mbedo.send() JSON telemetry uplinks and receives downlink JSON commands.
 */
class MbedoLoraTransport : public IMbedoTransport {
public:
  inline explicit MbedoLoraTransport(IMbedoLoraLink& link, const char* gatewayTargetId = "1");

  const char* name() const override { return "lora"; }
  inline bool begin(const MbedoTransportConfig& config) override;
  inline void loop() override;
  inline bool isReady() const override;
  bool supportsPush() const override { return true; }
  bool hasPendingPush() const override { return _rxCount > 0; }
  bool managesOwnLink() const override { return true; }

  inline bool sendTelemetry(
    const String& payload,
    int& outStatusCode,
    String& outResponseBody
  ) override;

  inline bool pollCommands(
    int& outStatusCode,
    String& outResponseBody
  ) override;

  inline void setGatewayTarget(const char* targetId);
  inline void setAttachClientId(bool attach);

private:
  IMbedoLoraLink& _link;
  String _gatewayTarget;
  String _clientId;
  bool _attachClientId;
  bool _configured;

  String _rxQueue[MBEDO_PUSH_QUEUE_SIZE];
  uint8_t _rxHead;
  uint8_t _rxTail;
  uint8_t _rxCount;

  inline void enqueueMessage(const String& msg);
  inline bool dequeueMessage(String& outMsg);
};

inline MbedoLoraTransport::MbedoLoraTransport(IMbedoLoraLink& link, const char* gatewayTargetId)
  : _link(link),
    _gatewayTarget(gatewayTargetId && strlen(gatewayTargetId) > 0 ? gatewayTargetId : "1"),
    _attachClientId(false),
    _configured(false),
    _rxHead(0),
    _rxTail(0),
    _rxCount(0) {}

inline void MbedoLoraTransport::setGatewayTarget(const char* targetId) {
  if (targetId && strlen(targetId) > 0) {
    _gatewayTarget = targetId;
  }
}

inline void MbedoLoraTransport::setAttachClientId(bool attach) {
  _attachClientId = attach;
}

inline bool MbedoLoraTransport::begin(const MbedoTransportConfig& config) {
  _clientId = config.clientId ? config.clientId : "";
  _configured = (_clientId.length() > 0 && _link.begin());
  return _configured;
}

inline bool MbedoLoraTransport::isReady() const {
  return _configured;
}

inline void MbedoLoraTransport::enqueueMessage(const String& msg) {
  if (_rxCount >= MBEDO_PUSH_QUEUE_SIZE) {
    _rxHead = (_rxHead + 1) % MBEDO_PUSH_QUEUE_SIZE;
    _rxCount--;
  }
  _rxQueue[_rxTail] = msg;
  _rxTail = (_rxTail + 1) % MBEDO_PUSH_QUEUE_SIZE;
  _rxCount++;
}

inline bool MbedoLoraTransport::dequeueMessage(String& outMsg) {
  if (_rxCount == 0) return false;
  outMsg = _rxQueue[_rxHead];
  _rxQueue[_rxHead] = "";
  _rxHead = (_rxHead + 1) % MBEDO_PUSH_QUEUE_SIZE;
  _rxCount--;
  return true;
}

inline void MbedoLoraTransport::loop() {
  if (!_configured) return;
  _link.loop();

  char srcId[16] = {0};
  uint8_t buf[225];
  int rssi = 0;
  float snr = 0.0f;
  while (true) {
    int n = _link.receivePacket(srcId, sizeof(srcId), buf, sizeof(buf) - 1, rssi, snr);
    if (n <= 0) break;
    buf[n] = '\0';
    String msg = reinterpret_cast<const char*>(buf);
    msg.trim();
    if (msg.startsWith(F("{")) && msg.endsWith(F("}"))) {
      enqueueMessage(msg);
    }
  }
}

inline bool MbedoLoraTransport::sendTelemetry(
  const String& payload,
  int& outStatusCode,
  String& outResponseBody
) {
  outStatusCode = 0;
  outResponseBody = "";
  if (!_configured || payload.length() == 0) return false;

  if (_attachClientId && payload.startsWith(F("{"))) {
    String wrapped;
    wrapped.reserve(_clientId.length() + payload.length() + 10);
    wrapped += F("{\"id\":\"");
    wrapped += _clientId;
    wrapped += F("\",");
    wrapped += payload.substring(1);
    if (!_link.sendPacket(_gatewayTarget.c_str(), reinterpret_cast<const uint8_t*>(wrapped.c_str()), wrapped.length())) {
      return false;
    }
  } else {
    if (!_link.sendPacket(_gatewayTarget.c_str(), reinterpret_cast<const uint8_t*>(payload.c_str()), payload.length())) {
      return false;
    }
  }

  outStatusCode = 200;
  return true;
}

inline bool MbedoLoraTransport::pollCommands(
  int& outStatusCode,
  String& outResponseBody
) {
  outStatusCode = 204;
  outResponseBody = "";
  if (!_configured) return false;
  if (dequeueMessage(outResponseBody)) {
    outStatusCode = 200;
  }
  return true;
}
