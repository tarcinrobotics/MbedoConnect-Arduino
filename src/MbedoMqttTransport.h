#pragma once

#include "MbedoConfig.h"
#include "MbedoTransport.h"
#include "MbedoSocketClient.h"

/**
 * Header-only zero-dependency MQTT 3.1.1 transport (TCP :1883 or MQTTS TLS :8883)
 * with QoS 1 publish/subscribe, automatic keepalive, and retained LWT presence.
 */
class MbedoMqttTransport : public IMbedoTransport {
public:
  inline MbedoMqttTransport(
    const char* brokerHost,
    uint16_t port = 8883,
    bool useTls = true
  );

  const char* name() const override { return "mqtt"; }
  inline bool begin(const MbedoTransportConfig& config) override;
  inline void end() override;
  inline void loop() override;
  inline bool isReady() const override;
  bool supportsPush() const override { return true; }
  bool hasPendingPush() const override { return _rxCount > 0; }

  inline bool sendTelemetry(
    const String& payload,
    int& outStatusCode,
    String& outResponseBody
  ) override;

  inline bool pollCommands(
    int& outStatusCode,
    String& outResponseBody
  ) override;

  inline bool sendAck(
    const String& ackUrl,
    const String& payload,
    int& outStatusCode,
    String& outResponseBody
  ) override;

  inline void setBroker(const char* brokerHost, uint16_t port = 8883, bool useTls = true);
  inline void setCredentials(const char* username, const char* password);
  inline void setTopics(
    const char* telemetryTopic,
    const char* commandsTopic,
    const char* statusTopic = nullptr
  );
  inline void setAckTopic(const char* ackTopic);
  inline void setQos(uint8_t qos);
  inline void setKeepAliveInterval(uint16_t seconds);
  inline void setReconnectInterval(unsigned long intervalMs);
  inline void setAllowInsecure(bool allowInsecure);
  inline bool isBrokerConnected();

#if MBEDO_HAS_BEARSSL
  inline void setTlsBufferSizes(uint16_t rxBytes, uint16_t txBytes) {
    _socket.setTlsBufferSizes(rxBytes, txBytes);
  }
#endif

private:
  String _brokerHost;
  uint16_t _port;
  bool _useTls;
  bool _allowInsecure;
  bool _configured;
  bool _connected;

  String _clientId;
  String _clientSecret;
  String _username;
  String _password;
  bool _customCreds;

  String _telemetryTopic;
  String _commandsTopic;
  String _statusTopic;
  String _ackTopic;
  bool _customTopics;
  bool _enableStatusLwt;
  bool _pingPending;

  const char* _rootCa;
  uint16_t _timeoutMs;
  uint16_t _keepAliveSec;
  uint8_t _qos;
  uint16_t _nextPacketId;

  unsigned long _reconnectIntervalMs;
  unsigned long _lastConnectAttemptMs;
  unsigned long _lastTxMs;
  unsigned long _lastRxMs;

  MbedoSocketClient _socket;
  String _rxQueue[MBEDO_PUSH_QUEUE_SIZE];
  uint8_t _rxHead;
  uint8_t _rxTail;
  uint8_t _rxCount;

  inline void resolveDefaults();
  inline bool connectBroker();
  inline bool publishPacket(const String& topic, const String& payload, uint8_t qos, bool retain);
  inline bool subscribeTopic(const String& topic, uint8_t qos);
  inline bool readNextPacket(uint8_t& outPacketType, uint16_t& outPacketId);
  inline void processIncomingPackets();
  inline void enqueueMessage(const String& msg);
  inline bool dequeueMessage(String& outMsg);

  static inline size_t encodeRemainingLength(uint32_t len, uint8_t out[4]);
  inline bool readRemainingLength(uint32_t& outLen);
  static inline size_t appendMqttString(uint8_t* dst, const String& s);
};

inline MbedoMqttTransport::MbedoMqttTransport(
  const char* brokerHost,
  uint16_t port,
  bool useTls
)
  : _brokerHost(brokerHost ? brokerHost : ""),
    _port(port),
    _useTls(useTls),
    _allowInsecure(false),
    _configured(false),
    _connected(false),
    _customCreds(false),
    _customTopics(false),
    _enableStatusLwt(true),
    _pingPending(false),
    _rootCa(nullptr),
    _timeoutMs(5000),
    _keepAliveSec(30),
    _qos(1),
    _nextPacketId(1),
    _reconnectIntervalMs(5000),
    _lastConnectAttemptMs(0),
    _lastTxMs(0),
    _lastRxMs(0),
    _rxHead(0),
    _rxTail(0),
    _rxCount(0) {}

inline void MbedoMqttTransport::setBroker(const char* brokerHost, uint16_t port, bool useTls) {
  _brokerHost = brokerHost ? brokerHost : "";
  _port = port;
  _useTls = useTls;
  end();
}

inline void MbedoMqttTransport::setCredentials(const char* username, const char* password) {
  _username = username ? username : "";
  _password = password ? password : "";
  _customCreds = true;
}

inline void MbedoMqttTransport::setTopics(
  const char* telemetryTopic,
  const char* commandsTopic,
  const char* statusTopic
) {
  _telemetryTopic = telemetryTopic ? telemetryTopic : "";
  _commandsTopic = commandsTopic ? commandsTopic : "";
  _statusTopic = statusTopic ? statusTopic : "";
  _customTopics = true;
  _enableStatusLwt = (_statusTopic.length() > 0);
}

inline void MbedoMqttTransport::setAckTopic(const char* ackTopic) {
  _ackTopic = ackTopic ? ackTopic : "";
}

inline void MbedoMqttTransport::setQos(uint8_t qos) {
  _qos = qos > 0 ? 1 : 0;
}

inline void MbedoMqttTransport::setKeepAliveInterval(uint16_t seconds) {
  _keepAliveSec = seconds >= 5 ? seconds : 5;
}

inline void MbedoMqttTransport::setReconnectInterval(unsigned long intervalMs) {
  _reconnectIntervalMs = intervalMs >= 1000 ? intervalMs : 1000;
}

inline void MbedoMqttTransport::setAllowInsecure(bool allowInsecure) {
  _allowInsecure = allowInsecure;
}

inline bool MbedoMqttTransport::isBrokerConnected() {
  return _connected && _socket.connected();
}

inline void MbedoMqttTransport::resolveDefaults() {
  if (!_customCreds) {
    _username = _clientId;
    _password = _clientSecret;
  }
  if (!_customTopics) {
    _telemetryTopic = "";
    _telemetryTopic.reserve(18 + _clientId.length());
    _telemetryTopic += F("mbedo/");
    _telemetryTopic += _clientId;
    _telemetryTopic += F("/telemetry");

    _commandsTopic = "";
    _commandsTopic.reserve(17 + _clientId.length());
    _commandsTopic += F("mbedo/");
    _commandsTopic += _clientId;
    _commandsTopic += F("/commands");

    if (_enableStatusLwt) {
      _statusTopic = "";
      _statusTopic.reserve(15 + _clientId.length());
      _statusTopic += F("mbedo/");
      _statusTopic += _clientId;
      _statusTopic += F("/status");
    }
  }
}

inline bool MbedoMqttTransport::begin(const MbedoTransportConfig& config) {
  _clientId = config.clientId ? config.clientId : "";
  _clientSecret = config.clientSecret ? config.clientSecret : "";
  _rootCa = config.rootCa;
  _timeoutMs = config.timeoutMs >= 500 ? config.timeoutMs : 500;
  _socket.setCustomClient(config.customClient, config.customClientIsTls);
  _socket.setLinkReadyCallback(config.linkReady);
  resolveDefaults();
  _configured = (_brokerHost.length() > 0 && _clientId.length() > 0 && _telemetryTopic.length() > 0);
  return _configured;
}

inline void MbedoMqttTransport::end() {
  if (_connected && _socket.connected()) {
    uint8_t disc[2] = {0xE0, 0x00};
    _socket.writeAll(disc, sizeof(disc));
  }
  _socket.stop();
  _connected = false;
  _pingPending = false;
}

inline bool MbedoMqttTransport::isReady() const {
  return _configured && _socket.isLinkReady();
}

inline void MbedoMqttTransport::enqueueMessage(const String& msg) {
  if (_rxCount >= MBEDO_PUSH_QUEUE_SIZE) {
    _rxHead = (_rxHead + 1) % MBEDO_PUSH_QUEUE_SIZE;
    _rxCount--;
  }
  _rxQueue[_rxTail] = msg;
  _rxTail = (_rxTail + 1) % MBEDO_PUSH_QUEUE_SIZE;
  _rxCount++;
}

inline bool MbedoMqttTransport::dequeueMessage(String& outMsg) {
  if (_rxCount == 0) return false;
  outMsg = _rxQueue[_rxHead];
  _rxQueue[_rxHead] = "";
  _rxHead = (_rxHead + 1) % MBEDO_PUSH_QUEUE_SIZE;
  _rxCount--;
  return true;
}

inline size_t MbedoMqttTransport::encodeRemainingLength(uint32_t len, uint8_t out[4]) {
  size_t idx = 0;
  do {
    uint8_t b = static_cast<uint8_t>(len % 128);
    len /= 128;
    if (len > 0) b |= 0x80;
    out[idx++] = b;
  } while (len > 0 && idx < 4);
  return idx;
}

inline bool MbedoMqttTransport::readRemainingLength(uint32_t& outLen) {
  outLen = 0;
  uint32_t multiplier = 1;
  for (int i = 0; i < 4; i++) {
    uint8_t encoded = 0;
    if (!_socket.readExact(&encoded, 1, _timeoutMs)) {
      return false;
    }
    outLen += static_cast<uint32_t>(encoded & 0x7F) * multiplier;
    if ((encoded & 0x80) == 0) return true;
    multiplier *= 128;
  }
  return false;
}

inline size_t MbedoMqttTransport::appendMqttString(uint8_t* dst, const String& s) {
  uint16_t len = static_cast<uint16_t>(s.length());
  dst[0] = static_cast<uint8_t>((len >> 8) & 0xFF);
  dst[1] = static_cast<uint8_t>(len & 0xFF);
  if (len > 0) {
    memcpy(&dst[2], s.c_str(), len);
  }
  return static_cast<size_t>(2 + len);
}

inline bool MbedoMqttTransport::connectBroker() {
  if (!isReady()) return false;

  if (!_socket.connect(_brokerHost.c_str(), _port, _useTls, _rootCa, _timeoutMs, _allowInsecure)) {
    return false;
  }

  uint8_t flags = 0x02;
  String willMsg = "offline";
  bool useLwt = (_enableStatusLwt && _statusTopic.length() > 0);
  if (useLwt) {
    flags |= 0x04 | 0x08 | 0x20;
  }
  if (_username.length() > 0) {
    flags |= 0x80;
    if (_password.length() > 0) flags |= 0x40;
  }

  uint32_t varAndPayloadLen = 10 + (2 + _clientId.length());
  if (useLwt) varAndPayloadLen += (2 + _statusTopic.length()) + (2 + willMsg.length());
  if (_username.length() > 0) {
    varAndPayloadLen += (2 + _username.length());
    if (_password.length() > 0) varAndPayloadLen += (2 + _password.length());
  }

  uint8_t remBuf[4];
  size_t remBytes = encodeRemainingLength(varAndPayloadLen, remBuf);
  size_t totalLen = 1 + remBytes + varAndPayloadLen;
  uint8_t pkt[MBEDO_MQTT_TX_BUF_SIZE];
  if (totalLen > sizeof(pkt)) {
    _socket.stop();
    return false;
  }
  size_t p = 0;
  pkt[p++] = 0x10;
  memcpy(&pkt[p], remBuf, remBytes);
  p += remBytes;

  pkt[p++] = 0x00; pkt[p++] = 0x04;
  pkt[p++] = 'M';  pkt[p++] = 'Q'; pkt[p++] = 'T'; pkt[p++] = 'T';
  pkt[p++] = 0x04;
  pkt[p++] = flags;
  pkt[p++] = static_cast<uint8_t>((_keepAliveSec >> 8) & 0xFF);
  pkt[p++] = static_cast<uint8_t>(_keepAliveSec & 0xFF);

  p += appendMqttString(&pkt[p], _clientId);
  if (useLwt) {
    p += appendMqttString(&pkt[p], _statusTopic);
    p += appendMqttString(&pkt[p], willMsg);
  }
  if (_username.length() > 0) {
    p += appendMqttString(&pkt[p], _username);
    if (_password.length() > 0) {
      p += appendMqttString(&pkt[p], _password);
    }
  }

  if (!_socket.writeAll(pkt, p)) {
    _socket.stop();
    return false;
  }

  uint8_t type = 0;
  uint16_t pktId = 0;
  if (!readNextPacket(type, pktId) || type != 0x20 || pktId != 0) {
    _socket.stop();
    return false;
  }

  _connected = true;
  _pingPending = false;
  _lastTxMs = millis();
  _lastRxMs = _lastTxMs;

  if (useLwt) {
    publishPacket(_statusTopic, "online", 1, true);
  }
  if (_commandsTopic.length() > 0) {
    subscribeTopic(_commandsTopic, _qos);
  }
  return _connected;
}

inline bool MbedoMqttTransport::publishPacket(const String& topic, const String& payload, uint8_t qos, bool retain) {
  if (!_connected || !_socket.connected()) return false;

  uint32_t varLen = 2 + topic.length() + (qos > 0 ? 2 : 0) + payload.length();
  uint8_t remBuf[4];
  size_t remBytes = encodeRemainingLength(varLen, remBuf);

  uint8_t fixedHeader = static_cast<uint8_t>(0x30 | ((qos & 0x01) << 1) | (retain ? 0x01 : 0x00));
  uint8_t prefix[160];
  if (1 + remBytes + 2 + topic.length() + 2 > sizeof(prefix)) return false;

  size_t p = 0;
  prefix[p++] = fixedHeader;
  memcpy(&prefix[p], remBuf, remBytes);
  p += remBytes;
  p += appendMqttString(&prefix[p], topic);

  uint16_t pktId = 0;
  if (qos > 0) {
    pktId = _nextPacketId++;
    if (_nextPacketId == 0) _nextPacketId = 1;
    prefix[p++] = static_cast<uint8_t>((pktId >> 8) & 0xFF);
    prefix[p++] = static_cast<uint8_t>(pktId & 0xFF);
  }

  if (!_socket.writeAll(prefix, p) ||
      !_socket.writeAll(reinterpret_cast<const uint8_t*>(payload.c_str()), payload.length())) {
    end();
    return false;
  }

  _lastTxMs = millis();

  if (qos > 0) {
    unsigned long start = millis();
    while (millis() - start < _timeoutMs) {
      if (_socket.available() > 0) {
        uint8_t rxType = 0;
        uint16_t rxId = 0;
        if (!readNextPacket(rxType, rxId)) {
          end();
          return false;
        }
        if (rxType == 0x40 && rxId == pktId) {
          return true;
        }
      }
      if (!_socket.connected()) {
        end();
        return false;
      }
      delay(2);
    }
    end();
    return false;
  }

  return true;
}

inline bool MbedoMqttTransport::subscribeTopic(const String& topic, uint8_t qos) {
  if (!_connected || !_socket.connected() || topic.length() == 0) return false;

  uint16_t pktId = _nextPacketId++;
  if (_nextPacketId == 0) _nextPacketId = 1;

  uint32_t varLen = 2 + 2 + topic.length() + 1;
  uint8_t remBuf[4];
  size_t remBytes = encodeRemainingLength(varLen, remBuf);

  uint8_t pkt[160];
  if (1 + remBytes + varLen > sizeof(pkt)) return false;

  size_t p = 0;
  pkt[p++] = 0x82;
  memcpy(&pkt[p], remBuf, remBytes);
  p += remBytes;
  pkt[p++] = static_cast<uint8_t>((pktId >> 8) & 0xFF);
  pkt[p++] = static_cast<uint8_t>(pktId & 0xFF);
  p += appendMqttString(&pkt[p], topic);
  pkt[p++] = qos > 0 ? 1 : 0;

  if (!_socket.writeAll(pkt, p)) {
    end();
    return false;
  }

  _lastTxMs = millis();

  unsigned long start = millis();
  while (millis() - start < _timeoutMs) {
    if (_socket.available() > 0) {
      uint8_t rxType = 0;
      uint16_t rxId = 0;
      if (!readNextPacket(rxType, rxId)) {
        end();
        return false;
      }
      if (rxType == 0x90 && rxId == pktId) {
        return true;
      }
    }
    if (!_socket.connected()) {
      end();
      return false;
    }
    delay(2);
  }
  return false;
}

inline bool MbedoMqttTransport::readNextPacket(uint8_t& outPacketType, uint16_t& outPacketId) {
  outPacketType = 0;
  outPacketId = 0;

  uint8_t firstByte = 0;
  if (!_socket.readExact(&firstByte, 1, _timeoutMs)) return false;

  uint32_t remLen = 0;
  if (!readRemainingLength(remLen)) return false;

  uint8_t pktType = firstByte & 0xF0;
  outPacketType = pktType;
  _lastRxMs = millis();
  _pingPending = false;

  if (remLen > 2048) {
    return false;
  }

  if (pktType == 0x20) {
    if (remLen < 2) return false;
    uint8_t buf[2];
    if (!_socket.readExact(buf, 2, _timeoutMs)) return false;
    outPacketId = buf[1];
    return true;
  }

  if (pktType == 0x40) {
    if (remLen < 2) return false;
    uint8_t buf[2];
    if (!_socket.readExact(buf, 2, _timeoutMs)) return false;
    outPacketId = (static_cast<uint16_t>(buf[0]) << 8) | static_cast<uint16_t>(buf[1]);
    return true;
  }

  if (pktType == 0x90) {
    if (remLen < 3) return false;
    uint8_t buf[16];
    size_t toRead = remLen <= sizeof(buf) ? remLen : sizeof(buf);
    if (!_socket.readExact(buf, toRead, _timeoutMs)) return false;
    outPacketId = (static_cast<uint16_t>(buf[0]) << 8) | static_cast<uint16_t>(buf[1]);
    return buf[2] != 0x80;
  }

  if (pktType == 0x30) {
    uint8_t qos = (firstByte >> 1) & 0x03;
    uint8_t topicLenBuf[2];
    if (remLen < 2 || !_socket.readExact(topicLenBuf, 2, _timeoutMs)) return false;
    uint16_t topicLen = (static_cast<uint16_t>(topicLenBuf[0]) << 8) | static_cast<uint16_t>(topicLenBuf[1]);
    uint32_t consumed = 2;

    if (consumed + topicLen > remLen) return false;
    uint8_t skipBuf[64];
    uint16_t skipRem = topicLen;
    while (skipRem > 0) {
      size_t chunk = skipRem > sizeof(skipBuf) ? sizeof(skipBuf) : static_cast<size_t>(skipRem);
      if (!_socket.readExact(skipBuf, chunk, _timeoutMs)) return false;
      skipRem -= static_cast<uint16_t>(chunk);
    }
    consumed += topicLen;

    uint16_t pktId = 0;
    if (qos > 0) {
      uint8_t idBuf[2];
      if (consumed + 2 > remLen || !_socket.readExact(idBuf, 2, _timeoutMs)) return false;
      pktId = (static_cast<uint16_t>(idBuf[0]) << 8) | static_cast<uint16_t>(idBuf[1]);
      consumed += 2;
    }

    uint32_t msgLen = remLen - consumed;
    String msg;
    msg.reserve(static_cast<unsigned int>(msgLen));
    uint8_t buf[129];
    while (msgLen > 0) {
      size_t chunk = msgLen > (sizeof(buf) - 1) ? (sizeof(buf) - 1) : static_cast<size_t>(msgLen);
      if (!_socket.readExact(buf, chunk, _timeoutMs)) return false;
      buf[chunk] = '\0';
      msg += reinterpret_cast<const char*>(buf);
      msgLen -= static_cast<uint32_t>(chunk);
    }

    if (qos == 1) {
      uint8_t puback[4] = {
        0x40,
        0x02,
        static_cast<uint8_t>((pktId >> 8) & 0xFF),
        static_cast<uint8_t>(pktId & 0xFF)
      };
      _socket.writeAll(puback, sizeof(puback));
    }

    if (msg.length() > 0) {
      enqueueMessage(msg);
    }
    return true;
  }

  uint8_t scratch[64];
  while (remLen > 0) {
    size_t chunk = remLen > sizeof(scratch) ? sizeof(scratch) : static_cast<size_t>(remLen);
    if (!_socket.readExact(scratch, chunk, _timeoutMs)) return false;
    remLen -= static_cast<uint32_t>(chunk);
  }
  return true;
}

inline void MbedoMqttTransport::processIncomingPackets() {
  while (_connected && _socket.available() > 0) {
    uint8_t type = 0;
    uint16_t pktId = 0;
    if (!readNextPacket(type, pktId)) {
      end();
      return;
    }
  }
}

inline void MbedoMqttTransport::loop() {
  if (!isReady()) return;

  unsigned long now = millis();
  if (!_connected || !_socket.connected()) {
    _connected = false;
    if (now - _lastConnectAttemptMs >= _reconnectIntervalMs) {
      _lastConnectAttemptMs = now;
      connectBroker();
    }
    return;
  }

  processIncomingPackets();

  unsigned long keepAliveMs = static_cast<unsigned long>(_keepAliveSec) * 1000UL;
  if (_connected && _pingPending && (now - _lastRxMs >= keepAliveMs + (keepAliveMs / 2UL))) {
    Serial.println(F("[MbedoMqtt] Keepalive timeout; reconnecting."));
    end();
    return;
  }
  if (_connected && !_pingPending && now - _lastTxMs >= keepAliveMs) {
    uint8_t ping[2] = {0xC0, 0x00};
    if (!_socket.writeAll(ping, sizeof(ping))) {
      end();
      return;
    }
    _lastTxMs = now;
    _pingPending = true;
  }
}

inline bool MbedoMqttTransport::sendTelemetry(
  const String& payload,
  int& outStatusCode,
  String& outResponseBody
) {
  outStatusCode = 0;
  outResponseBody = "";
  if (!isReady()) return false;

  if (!_connected || !_socket.connected()) {
    _connected = false;
    if (!connectBroker()) {
      return false;
    }
  }

  if (!publishPacket(_telemetryTopic, payload, _qos, false)) {
    return false;
  }

  outStatusCode = 200;
  return true;
}

inline bool MbedoMqttTransport::pollCommands(
  int& outStatusCode,
  String& outResponseBody
) {
  outStatusCode = 204;
  outResponseBody = "";
  if (!isReady()) return false;

  if (dequeueMessage(outResponseBody)) {
    outStatusCode = 200;
  }
  return true;
}

inline bool MbedoMqttTransport::sendAck(
  const String& ackUrl,
  const String& payload,
  int& outStatusCode,
  String& outResponseBody
) {
  (void)ackUrl;
  outStatusCode = 0;
  outResponseBody = "";
  if (!isReady()) return false;
  if (!_connected || !_socket.connected()) {
    _connected = false;
    if (!connectBroker()) return false;
  }
  const String& targetTopic = _ackTopic.length() > 0 ? _ackTopic : _telemetryTopic;
  if (!publishPacket(targetTopic, payload, _qos, false)) {
    return false;
  }
  outStatusCode = 200;
  return true;
}
