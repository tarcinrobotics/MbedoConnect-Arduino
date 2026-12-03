#pragma once

#include "MbedoConfig.h"
#include "MbedoTransport.h"
#include "MbedoSocketClient.h"

namespace mbedo_ws_detail {
static inline String base64Encode(const uint8_t* data, size_t len) {
  static const char B64_TABLE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  String out;
  out.reserve(static_cast<unsigned int>(((len + 2) / 3) * 4));
  for (size_t i = 0; i < len; i += 3) {
    uint32_t b = static_cast<uint32_t>(data[i]) << 16;
    if (i + 1 < len) b |= static_cast<uint32_t>(data[i + 1]) << 8;
    if (i + 2 < len) b |= static_cast<uint32_t>(data[i + 2]);

    out += B64_TABLE[(b >> 18) & 0x3F];
    out += B64_TABLE[(b >> 12) & 0x3F];
    out += (i + 1 < len) ? B64_TABLE[(b >> 6) & 0x3F] : '=';
    out += (i + 2 < len) ? B64_TABLE[b & 0x3F] : '=';
  }
  return out;
}

static inline uint32_t rotl32(uint32_t v, uint8_t bits) {
  return (v << bits) | (v >> (32 - bits));
}

static inline void sha1Compute(const uint8_t* input, size_t len, uint8_t outDigest[20]) {
  uint32_t h0 = 0x67452301UL;
  uint32_t h1 = 0xEFCDAB89UL;
  uint32_t h2 = 0x98BADCFEUL;
  uint32_t h3 = 0x10325476UL;
  uint32_t h4 = 0xC3D2E1F0UL;

  size_t paddedLen = ((len + 8) / 64 + 1) * 64;
  uint8_t block[128];
  if (paddedLen > sizeof(block)) return;
  memset(block, 0, paddedLen);
  memcpy(block, input, len);
  block[len] = 0x80;

  uint64_t bitLen = static_cast<uint64_t>(len) * 8ULL;
  for (int i = 0; i < 8; i++) {
    block[paddedLen - 1 - i] = static_cast<uint8_t>((bitLen >> (i * 8)) & 0xFF);
  }

  for (size_t offset = 0; offset < paddedLen; offset += 64) {
    uint32_t w[80];
    for (int i = 0; i < 16; i++) {
      const uint8_t* p = &block[offset + i * 4];
      w[i] = (static_cast<uint32_t>(p[0]) << 24) |
             (static_cast<uint32_t>(p[1]) << 16) |
             (static_cast<uint32_t>(p[2]) << 8) |
             static_cast<uint32_t>(p[3]);
    }
    for (int i = 16; i < 80; i++) {
      w[i] = rotl32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }

    uint32_t a = h0, b = h1, c = h2, d = h3, e = h4;
    for (int i = 0; i < 80; i++) {
      uint32_t f = 0, k = 0;
      if (i < 20) {
        f = (b & c) | ((~b) & d);
        k = 0x5A827999UL;
      } else if (i < 40) {
        f = b ^ c ^ d;
        k = 0x6ED9EBA1UL;
      } else if (i < 60) {
        f = (b & c) | (b & d) | (c & d);
        k = 0x8F1BBCDCUL;
      } else {
        f = b ^ c ^ d;
        k = 0xCA62C1D6UL;
      }
      uint32_t temp = rotl32(a, 5) + f + e + k + w[i];
      e = d;
      d = c;
      c = rotl32(b, 30);
      b = a;
      a = temp;
    }

    h0 += a;
    h1 += b;
    h2 += c;
    h3 += d;
    h4 += e;
  }

  uint32_t hs[5] = {h0, h1, h2, h3, h4};
  for (int i = 0; i < 5; i++) {
    outDigest[i * 4 + 0] = static_cast<uint8_t>((hs[i] >> 24) & 0xFF);
    outDigest[i * 4 + 1] = static_cast<uint8_t>((hs[i] >> 16) & 0xFF);
    outDigest[i * 4 + 2] = static_cast<uint8_t>((hs[i] >> 8) & 0xFF);
    outDigest[i * 4 + 3] = static_cast<uint8_t>(hs[i] & 0xFF);
  }
}
}  // namespace mbedo_ws_detail

/**
 * Header-only zero-dependency RFC 6455 WebSocket transport (ws:// and wss://) for
 * real-time sub-50 ms bidirectional telemetry and Spaces/SCADA command push.
 */
class MbedoWsTransport : public IMbedoTransport {
public:
  inline explicit MbedoWsTransport(const char* wsUrl = MBEDO_DEFAULT_WS_URL);

  const char* name() const override { return "websocket"; }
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

  inline void setUrl(const char* wsUrl);
  inline void setPingInterval(unsigned long intervalMs);
  inline void setReconnectInterval(unsigned long intervalMs);
  inline void setAllowInsecure(bool allowInsecure);
  inline void setWrapTelemetry(bool wrapTelemetry);
  inline bool isSocketConnected();

#if MBEDO_HAS_BEARSSL
  inline void setTlsBufferSizes(uint16_t rxBytes, uint16_t txBytes) override {
    _socket.setTlsBufferSizes(rxBytes, txBytes);
  }
#endif

private:
  String _wsUrl;
  String _host;
  String _path;
  uint16_t _port;
  bool _useTls;
  bool _allowInsecure;
  bool _wrapTelemetry;
  bool _configured;
  bool _connected;

  String _clientId;
  String _clientSecret;
  const char* _rootCa;
  uint16_t _timeoutMs;

  unsigned long _pingIntervalMs;
  unsigned long _reconnectIntervalMs;
  unsigned long _lastPingMs;
  unsigned long _lastRxMs;
  unsigned long _lastConnectAttemptMs;

  MbedoSocketClient _socket;
  String _rxFragBuf;
  uint8_t _rxFragOpcode;
  String _rxQueue[MBEDO_PUSH_QUEUE_SIZE];
  uint8_t _rxHead;
  uint8_t _rxTail;
  uint8_t _rxCount;

  inline bool parseUrl();
  inline bool connectHandshake();
  inline bool sendFrame(uint8_t opcode, const uint8_t* data, size_t len);
  inline void processIncomingFrames();
  inline void enqueueMessage(const String& msg);
  inline bool dequeueMessage(String& outMsg);
};

inline MbedoWsTransport::MbedoWsTransport(const char* wsUrl)
  : _wsUrl(wsUrl && strlen(wsUrl) > 0 ? wsUrl : MBEDO_DEFAULT_WS_URL),
    _port(443),
    _useTls(true),
    _allowInsecure(false),
    _wrapTelemetry(false),
    _configured(false),
    _connected(false),
    _rootCa(nullptr),
    _timeoutMs(5000),
    _pingIntervalMs(20000),
    _reconnectIntervalMs(5000),
    _lastPingMs(0),
    _lastRxMs(0),
    _lastConnectAttemptMs(0),
    _rxFragOpcode(0),
    _rxHead(0),
    _rxTail(0),
    _rxCount(0) {
#if MBEDO_HAS_BEARSSL && MBEDO_WIFI_IS_ESP8266
  _socket.setTlsBufferSizes(1024, 1024);
#endif
  parseUrl();
}

inline void MbedoWsTransport::setUrl(const char* wsUrl) {
  if (wsUrl && strlen(wsUrl) > 0) {
    _wsUrl = wsUrl;
    parseUrl();
    end();
  }
}

inline void MbedoWsTransport::setPingInterval(unsigned long intervalMs) {
  _pingIntervalMs = intervalMs;
}

inline void MbedoWsTransport::setReconnectInterval(unsigned long intervalMs) {
  _reconnectIntervalMs = intervalMs >= 1000 ? intervalMs : 1000;
}

inline void MbedoWsTransport::setAllowInsecure(bool allowInsecure) {
  _allowInsecure = allowInsecure;
}

inline void MbedoWsTransport::setWrapTelemetry(bool wrapTelemetry) {
  _wrapTelemetry = wrapTelemetry;
}

inline bool MbedoWsTransport::isSocketConnected() {
  return _connected && _socket.connected();
}

inline bool MbedoWsTransport::parseUrl() {
  _useTls = _wsUrl.startsWith("wss://");
  bool isPlain = _wsUrl.startsWith("ws://");
  if (!_useTls && !isPlain) return false;

  int schemeIdx = _wsUrl.indexOf("://");
  String rest = _wsUrl.substring(schemeIdx + 3);
  int slashIdx = rest.indexOf('/');
  String hostPort = slashIdx >= 0 ? rest.substring(0, slashIdx) : rest;
  _path = slashIdx >= 0 ? rest.substring(slashIdx) : "/";

  _port = _useTls ? 443 : 80;
  int colonIdx = hostPort.indexOf(':');
  if (colonIdx >= 0) {
    _host = hostPort.substring(0, colonIdx);
    _port = static_cast<uint16_t>(hostPort.substring(colonIdx + 1).toInt());
  } else {
    _host = hostPort;
  }
  return _host.length() > 0;
}

inline bool MbedoWsTransport::begin(const MbedoTransportConfig& config) {
  _clientId = config.clientId ? config.clientId : "";
  _clientSecret = config.clientSecret ? config.clientSecret : "";
  _rootCa = config.rootCa;
  _timeoutMs = config.timeoutMs >= 500 ? config.timeoutMs : 500;
  _socket.setCustomClient(config.customClient, config.customClientIsTls);
  _socket.setLinkReadyCallback(config.linkReady);
  _configured = (_clientId.length() > 0 && _clientSecret.length() > 0 && parseUrl());
  return _configured;
}

inline void MbedoWsTransport::end() {
  if (_connected && _socket.connected()) {
    sendFrame(0x08, nullptr, 0);
  }
  _socket.stop();
  _connected = false;
  _rxFragBuf = "";
  _rxFragOpcode = 0;
}

inline bool MbedoWsTransport::isReady() const {
  return _configured && _socket.isLinkReady();
}

inline void MbedoWsTransport::enqueueMessage(const String& msg) {
  if (_rxCount >= MBEDO_PUSH_QUEUE_SIZE) {
    _rxHead = (_rxHead + 1) % MBEDO_PUSH_QUEUE_SIZE;
    _rxCount--;
  }
  _rxQueue[_rxTail] = msg;
  _rxTail = (_rxTail + 1) % MBEDO_PUSH_QUEUE_SIZE;
  _rxCount++;
}

inline bool MbedoWsTransport::dequeueMessage(String& outMsg) {
  if (_rxCount == 0) return false;
  outMsg = _rxQueue[_rxHead];
  _rxQueue[_rxHead] = "";
  _rxHead = (_rxHead + 1) % MBEDO_PUSH_QUEUE_SIZE;
  _rxCount--;
  return true;
}

inline bool MbedoWsTransport::connectHandshake() {
  if (!isReady()) return false;
  _lastConnectAttemptMs = millis();

#if MBEDO_HAS_BEARSSL
  if (_useTls && !_allowInsecure && time(nullptr) < 1700000000L) {
    Serial.println(F("[MbedoWs] Waiting for NTP clock sync before TLS handshake..."));
    return false;
  }
#endif

  if (!_socket.connect(_host.c_str(), _port, _useTls, _rootCa, _timeoutMs, _allowInsecure)) {
    return false;
  }

  uint8_t nonce[16];
  for (size_t i = 0; i < sizeof(nonce); i++) {
    nonce[i] = static_cast<uint8_t>(random(0, 256));
  }
  String wsKey = mbedo_ws_detail::base64Encode(nonce, sizeof(nonce));

  String hostHeader;
  hostHeader.reserve(_host.length() + 8);
  hostHeader += _host;
  if (_port != (_useTls ? 443 : 80)) {
    hostHeader += ':';
    hostHeader += _port;
  }

  String req;
  req.reserve(static_cast<unsigned int>(256 + _path.length() + hostHeader.length() + _clientId.length() + _clientSecret.length()));
  req += F("GET ");
  req += _path;
  req += F(" HTTP/1.1\r\nHost: ");
  req += hostHeader;
  req += F("\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: ");
  req += wsKey;
  req += F("\r\nSec-WebSocket-Version: 13\r\nx-client-id: ");
  req += _clientId;
  req += F("\r\nx-client-secret: ");
  req += _clientSecret;
  req += F("\r\n\r\n");

  if (!_socket.writeAll(reinterpret_cast<const uint8_t*>(req.c_str()), req.length())) {
    Serial.println(F("[MbedoWs] Failed writing HTTP Upgrade request."));
    _socket.stop();
    return false;
  }

  String statusLine;
  if (!_socket.readLine(statusLine, _timeoutMs) || statusLine.indexOf("101") < 0) {
    Serial.print(F("[MbedoWs] Handshake rejected: "));
    Serial.println(statusLine.length() > 0 ? statusLine : F("(timeout)"));
    _socket.stop();
    return false;
  }

  String acceptExpected;
  {
    String concat = wsKey + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
    uint8_t digest[20] = {0};
    mbedo_ws_detail::sha1Compute(reinterpret_cast<const uint8_t*>(concat.c_str()), concat.length(), digest);
    acceptExpected = mbedo_ws_detail::base64Encode(digest, sizeof(digest));
  }

  bool upgradeOk = false;
  bool acceptOk = false;
  String line;
  while (_socket.readLine(line, _timeoutMs)) {
    if (line.length() == 0) break;
    String lower = line;
    lower.toLowerCase();
    if (lower.startsWith("upgrade:") && lower.indexOf("websocket") >= 0) {
      upgradeOk = true;
    } else if (lower.startsWith("sec-websocket-accept:")) {
      String val = line.substring(static_cast<unsigned int>(strlen("sec-websocket-accept:")));
      val.trim();
      acceptOk = (val == acceptExpected);
    }
  }

  if (!upgradeOk || !acceptOk) {
    Serial.println(F("[MbedoWs] Invalid Upgrade or Sec-WebSocket-Accept header."));
    _socket.stop();
    return false;
  }

  _connected = true;
  _lastPingMs = millis();
  _lastRxMs = _lastPingMs;
  _rxFragBuf = "";
  _rxFragOpcode = 0;
  Serial.println(F("[MbedoWs] Connected."));
  return true;
}

inline bool MbedoWsTransport::sendFrame(uint8_t opcode, const uint8_t* data, size_t len) {
  if (!_connected || !_socket.connected()) return false;

  uint8_t header[14];
  size_t hLen = 0;
  header[hLen++] = static_cast<uint8_t>(0x80 | (opcode & 0x0F));

  if (len <= 125) {
    header[hLen++] = static_cast<uint8_t>(0x80 | len);
  } else if (len <= 65535) {
    header[hLen++] = static_cast<uint8_t>(0x80 | 126);
    header[hLen++] = static_cast<uint8_t>((len >> 8) & 0xFF);
    header[hLen++] = static_cast<uint8_t>(len & 0xFF);
  } else {
    return false;
  }

  uint8_t mask[4];
  for (size_t i = 0; i < 4; i++) {
    mask[i] = static_cast<uint8_t>(random(0, 256));
    header[hLen++] = mask[i];
  }

  if (!_socket.writeAll(header, hLen)) {
    end();
    return false;
  }

  if (len > 0 && data) {
    uint8_t buf[128];
    size_t sent = 0;
    while (sent < len) {
      size_t chunk = len - sent;
      if (chunk > sizeof(buf)) chunk = sizeof(buf);
      for (size_t i = 0; i < chunk; i++) {
        buf[i] = data[sent + i] ^ mask[(sent + i) % 4];
      }
      if (!_socket.writeAll(buf, chunk)) {
        end();
        return false;
      }
      sent += chunk;
    }
  }

  return true;
}

inline void MbedoWsTransport::processIncomingFrames() {
  while (_connected && _socket.available() >= 2) {
    uint8_t hdr[2];
    if (!_socket.readExact(hdr, 2, _timeoutMs)) {
      end();
      return;
    }

    bool fin = (hdr[0] & 0x80) != 0;
    uint8_t opcode = hdr[0] & 0x0F;
    bool masked = (hdr[1] & 0x80) != 0;
    uint64_t payloadLen = hdr[1] & 0x7F;

    if (payloadLen == 126) {
      uint8_t ext[2];
      if (!_socket.readExact(ext, 2, _timeoutMs)) {
        end();
        return;
      }
      payloadLen = (static_cast<uint64_t>(ext[0]) << 8) | static_cast<uint64_t>(ext[1]);
    } else if (payloadLen == 127) {
      uint8_t ext[8];
      if (!_socket.readExact(ext, 8, _timeoutMs)) {
        end();
        return;
      }
      payloadLen = 0;
      for (int i = 0; i < 8; i++) {
        payloadLen = (payloadLen << 8) | static_cast<uint64_t>(ext[i]);
      }
    }

    uint8_t mask[4] = {0, 0, 0, 0};
    if (masked && !_socket.readExact(mask, 4, _timeoutMs)) {
      end();
      return;
    }

    if (payloadLen > 2048) {
      end();
      return;
    }

    String msg;
    if (payloadLen > 0) {
      msg.reserve(static_cast<unsigned int>(payloadLen));
      uint8_t buf[129];
      size_t remaining = static_cast<size_t>(payloadLen);
      size_t idx = 0;
      while (remaining > 0) {
        size_t chunk = remaining > (sizeof(buf) - 1) ? (sizeof(buf) - 1) : remaining;
        if (!_socket.readExact(buf, chunk, _timeoutMs)) {
          end();
          return;
        }
        if (masked) {
          for (size_t i = 0; i < chunk; i++) {
            buf[i] ^= mask[(idx + i) % 4];
          }
        }
        buf[chunk] = '\0';
        msg += reinterpret_cast<const char*>(buf);
        idx += chunk;
        remaining -= chunk;
      }
    }

    _lastRxMs = millis();

    if (opcode == 0x08) {
      end();
      return;
    } else if (opcode == 0x09) {
      sendFrame(0x0A, reinterpret_cast<const uint8_t*>(msg.c_str()), msg.length());
    } else if (opcode == 0x0A) {
      // Pong received; _lastRxMs already refreshed above.
    } else if (opcode == 0x01 || opcode == 0x02) {
      if (fin) {
        if (msg.length() > 0) {
          enqueueMessage(msg);
        }
        _rxFragBuf = "";
        _rxFragOpcode = 0;
      } else {
        _rxFragOpcode = opcode;
        _rxFragBuf = msg;
      }
    } else if (opcode == 0x00 && (_rxFragOpcode == 0x01 || _rxFragOpcode == 0x02)) {
      if (_rxFragBuf.length() + msg.length() <= 2048) {
        _rxFragBuf += msg;
      }
      if (fin) {
        if (_rxFragBuf.length() > 0) {
          enqueueMessage(_rxFragBuf);
        }
        _rxFragBuf = "";
        _rxFragOpcode = 0;
      }
    }
  }
}

inline void MbedoWsTransport::loop() {
  if (!isReady()) return;

  unsigned long now = millis();
  if (!_connected || !_socket.connected()) {
    _connected = false;
    if (now - _lastConnectAttemptMs >= _reconnectIntervalMs) {
      _lastConnectAttemptMs = now;
      connectHandshake();
    }
    return;
  }

  processIncomingFrames();

  if (_connected && _pingIntervalMs > 0) {
    // Refresh now after processIncomingFrames(), since _lastRxMs may update during frame reads.
    now = millis();
    unsigned long rxTimeoutMs = (_pingIntervalMs * 2UL) + (_pingIntervalMs / 2UL);
    if (now >= _lastRxMs && (now - _lastRxMs) >= rxTimeoutMs) {
      Serial.println(F("[MbedoWs] Ping timeout; reconnecting."));
      end();
      return;
    }
    if (now >= _lastPingMs && (now - _lastPingMs) >= _pingIntervalMs) {
      _lastPingMs = now;
      sendFrame(0x09, nullptr, 0);
    }
  }
}

inline bool MbedoWsTransport::sendTelemetry(
  const String& payload,
  int& outStatusCode,
  String& outResponseBody
) {
  outStatusCode = 0;
  outResponseBody = "";
  if (!isReady()) return false;

  if (!_connected || !_socket.connected()) {
    _connected = false;
    if (_lastConnectAttemptMs != 0 && millis() - _lastConnectAttemptMs < _reconnectIntervalMs) {
      return false;
    }
    if (!connectHandshake()) {
      return false;
    }
  }

  if (_wrapTelemetry) {
    String frameBody;
    frameBody.reserve(40 + _clientId.length() + payload.length());
    frameBody += F("{\"type\":\"telemetry\",\"clientId\":\"");
    frameBody += _clientId;
    frameBody += F("\",\"data\":");
    frameBody += payload;
    frameBody += '}';
    if (!sendFrame(0x01, reinterpret_cast<const uint8_t*>(frameBody.c_str()), frameBody.length())) {
      return false;
    }
  } else {
    if (!sendFrame(0x01, reinterpret_cast<const uint8_t*>(payload.c_str()), payload.length())) {
      return false;
    }
  }

  outStatusCode = 200;
  return true;
}

inline bool MbedoWsTransport::pollCommands(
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
