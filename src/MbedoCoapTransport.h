#pragma once

#include <Arduino.h>
#include <Udp.h>
#include "MbedoConfig.h"
#include "MbedoBoard.h"
#include "MbedoTransport.h"

#if MBEDO_HAS_WIFI && defined(__has_include)
  #if __has_include(<WiFiUdp.h>)
    #include <WiFiUdp.h>
    #define MBEDO_HAS_WIFI_UDP 1
  #endif
#endif

#ifndef MBEDO_HAS_WIFI_UDP
  #define MBEDO_HAS_WIFI_UDP 0
#endif

/**
 * Header-only zero-dependency RFC 7252 CoAP (over UDP) northbound transport.
 * Works natively over WiFiUDP on ESP32, ESP8266, Pico W, UNO R4 WiFi, and WiFiNINA,
 * or over any injected Arduino UDP* (e.g. EthernetUDP) via setUdp(ethUdp).
 */
class MbedoCoapTransport : public IMbedoTransport {
public:
  inline explicit MbedoCoapTransport(const char* coapUrl = MBEDO_DEFAULT_COAP_URL);

  const char* name() const override { return "coap"; }
  inline bool begin(const MbedoTransportConfig& config) override;
  inline void end() override;
  inline bool isReady() const override;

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

  inline void setUrl(const char* coapUrl);
  inline void setPaths(const char* telemetryPath, const char* commandsPath, const char* ackPath = nullptr);
  inline void setUdp(UDP& udp);
  inline void setLocalPort(uint16_t localPort);
  inline void setConfirmable(bool confirmable);
  inline void setMaxRetries(uint8_t retries);
  inline void setSendAuthQuery(bool enabled);

private:
  String _coapUrl;
  String _host;
  String _telemetryPath;
  String _commandsPath;
  String _ackPath;
  uint16_t _port;
  uint16_t _localPort;

  String _clientId;
  String _clientSecret;
  uint16_t _timeoutMs;
  bool _confirmable;
  uint8_t _maxRetries;
  bool _sendAuthQuery;
  bool _configured;
  bool _udpStarted;
  uint16_t _nextMessageId;
  uint16_t _nextToken;

  UDP* _customUdp;
  MbedoLinkReadyCallback _linkReady;
#if MBEDO_HAS_WIFI_UDP
  WiFiUDP _wifiUdp;
#endif

  inline UDP* activeUdp();
  inline bool ensureUdpStarted();
  inline bool parseUrl();
  inline void derivePaths();
  static inline size_t encodeOptionHeader(uint16_t delta, size_t len, uint8_t* dst);
  inline bool transactCoap(
    uint8_t methodCode,
    const String& path,
    const String& payload,
    int& outStatusCode,
    String& outResponseBody
  );
};

inline MbedoCoapTransport::MbedoCoapTransport(const char* coapUrl)
  : _coapUrl(coapUrl && strlen(coapUrl) > 0 ? coapUrl : MBEDO_DEFAULT_COAP_URL),
    _ackPath("/api/v1/commands/ack"),
    _port(5683),
    _localPort(0),
    _timeoutMs(2000),
    _confirmable(true),
    _maxRetries(2),
    _sendAuthQuery(true),
    _configured(false),
    _udpStarted(false),
    _nextMessageId(1),
    _nextToken(0x1001),
    _customUdp(nullptr),
    _linkReady(nullptr) {
  parseUrl();
  derivePaths();
}

inline void MbedoCoapTransport::setUrl(const char* coapUrl) {
  if (coapUrl && strlen(coapUrl) > 0) {
    _coapUrl = coapUrl;
    parseUrl();
    derivePaths();
    end();
  }
}

inline void MbedoCoapTransport::setPaths(const char* telemetryPath, const char* commandsPath, const char* ackPath) {
  if (telemetryPath && strlen(telemetryPath) > 0) _telemetryPath = telemetryPath;
  if (commandsPath && strlen(commandsPath) > 0) _commandsPath = commandsPath;
  if (ackPath && strlen(ackPath) > 0) _ackPath = ackPath;
}

inline void MbedoCoapTransport::setUdp(UDP& udp) {
  if (_customUdp != &udp) {
    end();
    _customUdp = &udp;
  }
}

inline void MbedoCoapTransport::setLocalPort(uint16_t localPort) {
  _localPort = localPort;
  end();
}

inline void MbedoCoapTransport::setConfirmable(bool confirmable) {
  _confirmable = confirmable;
}

inline void MbedoCoapTransport::setMaxRetries(uint8_t retries) {
  _maxRetries = retries <= 5 ? retries : 5;
}

inline void MbedoCoapTransport::setSendAuthQuery(bool enabled) {
  _sendAuthQuery = enabled;
}

inline UDP* MbedoCoapTransport::activeUdp() {
  if (_customUdp) return _customUdp;
#if MBEDO_HAS_WIFI_UDP
  return &_wifiUdp;
#else
  return nullptr;
#endif
}

inline bool MbedoCoapTransport::parseUrl() {
  if (!_coapUrl.startsWith(F("coap://"))) return false;
  String rest = _coapUrl.substring(7);
  int slashIdx = rest.indexOf('/');
  String hostPort = slashIdx >= 0 ? rest.substring(0, slashIdx) : rest;
  _telemetryPath = slashIdx >= 0 ? rest.substring(slashIdx) : "/";

  _port = 5683;
  int colonIdx = hostPort.indexOf(':');
  if (colonIdx >= 0) {
    _host = hostPort.substring(0, colonIdx);
    uint16_t p = static_cast<uint16_t>(hostPort.substring(colonIdx + 1).toInt());
    if (p > 0) _port = p;
  } else {
    _host = hostPort;
  }
  return _host.length() > 0;
}

inline void MbedoCoapTransport::derivePaths() {
  int idx = _telemetryPath.indexOf(F("/api/v1/telemetry"));
  if (idx >= 0) {
    String base = _telemetryPath.substring(0, idx);
    _commandsPath = base;
    _commandsPath += F("/api/v1/commands/pending");
    _ackPath = base;
    _ackPath += F("/api/v1/commands/ack");
  } else {
    _commandsPath = F("/api/v1/commands/pending");
    _ackPath = F("/api/v1/commands/ack");
  }
}

inline bool MbedoCoapTransport::begin(const MbedoTransportConfig& config) {
  _clientId = config.clientId ? config.clientId : "";
  _clientSecret = config.clientSecret ? config.clientSecret : "";
  _timeoutMs = config.timeoutMs >= 500 ? config.timeoutMs : 500;
  _linkReady = config.linkReady;
  _configured = (_clientId.length() > 0 && parseUrl() && activeUdp() != nullptr);
  return _configured;
}

inline void MbedoCoapTransport::end() {
  UDP* u = activeUdp();
  if (u && _udpStarted) {
    u->stop();
  }
  _udpStarted = false;
}

inline bool MbedoCoapTransport::isReady() const {
  if (!_configured) return false;
  if (_linkReady) return _linkReady();
  if (_customUdp) return true;
  return mbedoCheckDefaultLinkReady();
}

inline bool MbedoCoapTransport::ensureUdpStarted() {
  UDP* u = activeUdp();
  if (!u) return false;
  if (_udpStarted) return true;
  uint16_t bindPort = _localPort > 0 ? _localPort : static_cast<uint16_t>(56830 + (_nextMessageId & 0x03FF));
  _udpStarted = (u->begin(bindPort) != 0);
  return _udpStarted;
}

inline size_t MbedoCoapTransport::encodeOptionHeader(uint16_t delta, size_t len, uint8_t* dst) {
  size_t pos = 0;
  uint8_t dNib = delta < 13 ? static_cast<uint8_t>(delta) : (delta < 269 ? 13 : 14);
  uint8_t lNib = len < 13 ? static_cast<uint8_t>(len) : (len < 269 ? 13 : 14);
  dst[pos++] = static_cast<uint8_t>((dNib << 4) | (lNib & 0x0F));
  if (dNib == 13) {
    dst[pos++] = static_cast<uint8_t>(delta - 13);
  } else if (dNib == 14) {
    uint16_t ext = delta - 269;
    dst[pos++] = static_cast<uint8_t>((ext >> 8) & 0xFF);
    dst[pos++] = static_cast<uint8_t>(ext & 0xFF);
  }
  if (lNib == 13) {
    dst[pos++] = static_cast<uint8_t>(len - 13);
  } else if (lNib == 14) {
    uint16_t ext = static_cast<uint16_t>(len - 269);
    dst[pos++] = static_cast<uint8_t>((ext >> 8) & 0xFF);
    dst[pos++] = static_cast<uint8_t>(ext & 0xFF);
  }
  return pos;
}

inline bool MbedoCoapTransport::transactCoap(
  uint8_t methodCode,
  const String& path,
  const String& payload,
  int& outStatusCode,
  String& outResponseBody
) {
  outStatusCode = 0;
  outResponseBody = "";
  if (!isReady() || !ensureUdpStarted()) return false;
  UDP* u = activeUdp();
  if (!u) return false;

  uint8_t pkt[MBEDO_JSON_DOC_SIZE + 192];
  size_t pos = 0;

  uint16_t msgId = _nextMessageId++;
  if (_nextMessageId == 0) _nextMessageId = 1;
  uint16_t token = _nextToken++;
  if (_nextToken == 0) _nextToken = 1;

  uint8_t type = _confirmable ? 0x00 : 0x01;
  pkt[pos++] = static_cast<uint8_t>(0x40 | (type << 4) | 0x02);
  pkt[pos++] = methodCode;
  pkt[pos++] = static_cast<uint8_t>((msgId >> 8) & 0xFF);
  pkt[pos++] = static_cast<uint8_t>(msgId & 0xFF);
  pkt[pos++] = static_cast<uint8_t>((token >> 8) & 0xFF);
  pkt[pos++] = static_cast<uint8_t>(token & 0xFF);

  uint16_t prevOpt = 0;

  // Option 11: Uri-Path segments
  int start = 0;
  while (start < static_cast<int>(path.length())) {
    if (path[start] == '/') {
      start++;
      continue;
    }
    int slash = path.indexOf('/', start);
    String seg = slash >= 0 ? path.substring(start, slash) : path.substring(start);
    start = slash >= 0 ? slash + 1 : static_cast<int>(path.length());
    if (seg.length() == 0) continue;

    uint16_t delta = 11 - prevOpt;
    if (pos + 5 + seg.length() >= sizeof(pkt)) return false;
    pos += encodeOptionHeader(delta, seg.length(), &pkt[pos]);
    memcpy(&pkt[pos], seg.c_str(), seg.length());
    pos += seg.length();
    prevOpt = 11;
  }

  // Option 12: Content-Format = 50 (application/json)
  if (payload.length() > 0) {
    uint16_t delta = 12 - prevOpt;
    if (pos + 4 >= sizeof(pkt)) return false;
    pos += encodeOptionHeader(delta, 1, &pkt[pos]);
    pkt[pos++] = 50;
    prevOpt = 12;
  }

  // Option 15: Uri-Query (auth)
  if (_sendAuthQuery && _clientId.length() > 0) {
    String q1;
    q1.reserve(10 + _clientId.length());
    q1 += F("clientId=");
    q1 += _clientId;
    uint16_t delta1 = 15 - prevOpt;
    if (pos + 5 + q1.length() >= sizeof(pkt)) return false;
    pos += encodeOptionHeader(delta1, q1.length(), &pkt[pos]);
    memcpy(&pkt[pos], q1.c_str(), q1.length());
    pos += q1.length();
    prevOpt = 15;

    if (_clientSecret.length() > 0) {
      String q2;
      q2.reserve(14 + _clientSecret.length());
      q2 += F("clientSecret=");
      q2 += _clientSecret;
      if (pos + 5 + q2.length() >= sizeof(pkt)) return false;
      pos += encodeOptionHeader(0, q2.length(), &pkt[pos]);
      memcpy(&pkt[pos], q2.c_str(), q2.length());
      pos += q2.length();
    }
  }

  if (payload.length() > 0) {
    if (pos + 1 + payload.length() > sizeof(pkt)) return false;
    pkt[pos++] = 0xFF;
    memcpy(&pkt[pos], payload.c_str(), payload.length());
    pos += payload.length();
  }

  uint8_t attempts = _confirmable ? static_cast<uint8_t>(_maxRetries + 1) : 1;
  uint8_t rx[MBEDO_MAX_HTTP_RESPONSE < 1024 ? MBEDO_MAX_HTTP_RESPONSE : 1024];

  for (uint8_t attempt = 0; attempt < attempts; attempt++) {
    if (!u->beginPacket(_host.c_str(), _port)) {
      return false;
    }
    u->write(pkt, pos);
    if (!u->endPacket()) {
      return false;
    }

    if (!_confirmable) {
      outStatusCode = 200;
      return true;
    }

    unsigned long startWait = millis();
    while (millis() - startWait < _timeoutMs) {
      int pktSize = u->parsePacket();
      if (pktSize >= 4) {
        size_t toRead = static_cast<size_t>(pktSize);
        if (toRead > sizeof(rx)) toRead = sizeof(rx);
        int n = u->read(rx, toRead);
        if (n >= 4) {
          uint8_t ver = (rx[0] >> 6) & 0x03;
          uint8_t rxType = (rx[0] >> 4) & 0x03;
          uint8_t tkl = rx[0] & 0x0F;
          uint8_t code = rx[1];
          uint16_t rxMsgId = (static_cast<uint16_t>(rx[2]) << 8) | static_cast<uint16_t>(rx[3]);

          if (ver != 1 || tkl > 8 || static_cast<size_t>(4 + tkl) > static_cast<size_t>(n)) {
            continue;
          }

          bool tokenMatch = (tkl == 2 && rx[4] == pkt[4] && rx[5] == pkt[5]);
          bool msgIdMatch = (rxMsgId == msgId);
          if (!msgIdMatch && !tokenMatch) {
            continue;
          }

          if (rxType == 3) {
            // RST
            outStatusCode = 500;
            return false;
          }

          uint8_t codeClass = (code >> 5) & 0x07;
          uint8_t codeDetail = code & 0x1F;
          outStatusCode = static_cast<int>(codeClass) * 100 + static_cast<int>(codeDetail);
          if (outStatusCode == 0) {
            // Empty ACK; keep waiting briefly for separate CON/NON response
            continue;
          }

          size_t idx = static_cast<size_t>(4 + tkl);
          while (idx < static_cast<size_t>(n)) {
            if (rx[idx] == 0xFF) {
              idx++;
              if (idx < static_cast<size_t>(n)) {
                size_t bodyLen = static_cast<size_t>(n) - idx;
                outResponseBody.reserve(static_cast<unsigned int>(bodyLen + 1));
                for (size_t k = 0; k < bodyLen; k++) {
                  outResponseBody += static_cast<char>(rx[idx + k]);
                }
              }
              break;
            }
            uint8_t d = (rx[idx] >> 4) & 0x0F;
            uint8_t l = rx[idx] & 0x0F;
            idx++;
            if (d == 13) idx += 1;
            else if (d == 14) idx += 2;
            else if (d == 15) break;

            size_t optLen = l;
            if (l == 13 && idx < static_cast<size_t>(n)) {
              optLen = 13 + rx[idx];
              idx += 1;
            } else if (l == 14 && idx + 1 < static_cast<size_t>(n)) {
              optLen = 269 + ((static_cast<size_t>(rx[idx]) << 8) | rx[idx + 1]);
              idx += 2;
            } else if (l == 15) {
              break;
            }
            idx += optLen;
          }
          return true;
        }
      }
      delay(2);
    }
  }
  return false;
}

inline bool MbedoCoapTransport::sendTelemetry(
  const String& payload,
  int& outStatusCode,
  String& outResponseBody
) {
  return transactCoap(0x02, _telemetryPath, payload, outStatusCode, outResponseBody);
}

inline bool MbedoCoapTransport::pollCommands(
  int& outStatusCode,
  String& outResponseBody
) {
  return transactCoap(0x01, _commandsPath, "", outStatusCode, outResponseBody);
}

inline bool MbedoCoapTransport::sendAck(
  const String& ackUrl,
  const String& payload,
  int& outStatusCode,
  String& outResponseBody
) {
  (void)ackUrl;
  return transactCoap(0x02, _ackPath, payload, outStatusCode, outResponseBody);
}
