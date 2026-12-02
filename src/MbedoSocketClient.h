#pragma once

#include <Arduino.h>
#include "MbedoBoard.h"

/**
 * Header-only cross-board TCP / TLS Client wrapper shared by WebSocket and MQTT transports.
 * Supports:
 *   - Native board Wi-Fi/TLS (ESP32, ESP8266 BearSSL, Pico W BearSSL, UNO R4 WiFi, WiFiNINA,
 *     Arduino GIGA/Portenta, VEGA ARIES IoT v2.0, ESP-AT)
 *   - Any user-injected Arduino Client* (EthernetClient W5100/W5500, TinyGsmClient, STM32 Ethernet)
 */
class MbedoSocketClient {
public:
  inline MbedoSocketClient();
  inline ~MbedoSocketClient();

  inline void setCustomClient(Client* client, bool isTls = false);
  inline void setLinkReadyCallback(MbedoLinkReadyCallback cb);

  inline bool connect(
    const char* host,
    uint16_t port,
    bool useTls,
    const char* rootCa,
    uint16_t timeoutMs,
    bool allowInsecure = false
  );

  inline void stop();
  inline bool connected();
  inline int available();
  inline int read();
  inline int read(uint8_t* buf, size_t size);
  inline bool readExact(uint8_t* dst, size_t len, uint16_t timeoutMs);
  inline bool readLine(String& outLine, uint16_t timeoutMs);
  inline bool writeAll(const uint8_t* data, size_t len);
  inline void flush();
  inline Client* stream();
  inline bool isLinkReady() const;

#if MBEDO_HAS_BEARSSL
  inline void setTlsBufferSizes(uint16_t rxBytes, uint16_t txBytes);
#endif

private:
#if MBEDO_HAS_BEARSSL
  BearSSL::WiFiClientSecure _tls;
  BearSSL::X509List* _cert;
  BearSSL::Session _tlsSession;
  const char* _lastRootCa;
#elif MBEDO_WIFI_IS_ESP32
  WiFiClientSecure _tls;
  const char* _lastRootCa;
#elif MBEDO_WIFI_IS_WIFIS3 || MBEDO_WIFI_IS_NINA || MBEDO_WIFI_IS_VEGA_NINA || MBEDO_WIFI_IS_MBED
  WiFiSSLClient _tls;
#endif
#if MBEDO_HAS_WIFI
  WiFiClient _plain;
#endif
  Client* _customClient;
  bool _customClientIsTls;
  bool _useTls;
  MbedoLinkReadyCallback _linkReady;
};

inline MbedoSocketClient::MbedoSocketClient()
  :
#if MBEDO_HAS_BEARSSL
    _cert(nullptr),
    _lastRootCa(nullptr),
#elif MBEDO_WIFI_IS_ESP32
    _lastRootCa(nullptr),
#endif
    _customClient(nullptr),
    _customClientIsTls(false),
    _useTls(false),
    _linkReady(nullptr) {}

inline MbedoSocketClient::~MbedoSocketClient() {
  stop();
#if MBEDO_HAS_BEARSSL
  delete _cert;
  _cert = nullptr;
#endif
}

inline void MbedoSocketClient::setCustomClient(Client* client, bool isTls) {
  if (_customClient != client) {
    stop();
  }
  _customClient = client;
  _customClientIsTls = isTls;
}

inline void MbedoSocketClient::setLinkReadyCallback(MbedoLinkReadyCallback cb) {
  _linkReady = cb;
}

inline bool MbedoSocketClient::isLinkReady() const {
  if (_linkReady) return _linkReady();
  if (_customClient) return true;
  return mbedoCheckDefaultLinkReady();
}

inline Client* MbedoSocketClient::stream() {
  if (_customClient) return _customClient;
#if MBEDO_HAS_WIFI
  #if MBEDO_HAS_SSL_CLIENT
  return _useTls ? static_cast<Client*>(&_tls) : static_cast<Client*>(&_plain);
  #else
  return static_cast<Client*>(&_plain);
  #endif
#else
  return nullptr;
#endif
}

inline bool MbedoSocketClient::connect(
  const char* host,
  uint16_t port,
  bool useTls,
  const char* rootCa,
  uint16_t timeoutMs,
  bool allowInsecure
) {
  stop();
  _useTls = useTls;
  if (!host || strlen(host) == 0 || !isLinkReady()) {
    return false;
  }

  if (_customClient) {
    if (useTls && !_customClientIsTls) {
      Serial.println(F("[MbedoSocket] Custom Client is non-TLS; pass isTls=true or use ws:///mqtt://."));
      return false;
    }
    _customClient->setTimeout(timeoutMs >= 500 ? timeoutMs : 500);
    return _customClient->connect(host, port);
  }

#if !MBEDO_HAS_WIFI
  (void)port;
  (void)rootCa;
  (void)timeoutMs;
  (void)allowInsecure;
  Serial.println(F("[MbedoSocket] Non-WiFi board requires Mbedo.setClient(&ethClient)."));
  return false;
#else
  if (useTls) {
#if !MBEDO_HAS_SSL_CLIENT
    Serial.println(F("[MbedoSocket] Board Wi-Fi backend has no native TLS; use custom SSL Client or plain ws:///mqtt://."));
    return false;
#elif MBEDO_HAS_BEARSSL
    _tls.setSession(&_tlsSession);
    bool hasRootCa = (rootCa != nullptr) &&
  #if MBEDO_WIFI_IS_ESP8266
      ((reinterpret_cast<uintptr_t>(rootCa) >= 0x40200000UL
          ? pgm_read_byte(rootCa)
          : *rootCa) != '\0');
  #else
      (strlen(rootCa) > 0);
  #endif
    if (allowInsecure || !hasRootCa) {
      _tls.setInsecure();
      _lastRootCa = nullptr;
    } else if (_lastRootCa != rootCa || !_cert) {
      delete _cert;
      _cert = new BearSSL::X509List(rootCa);
      _tls.setTrustAnchors(_cert);
      _lastRootCa = rootCa;
    }
#elif MBEDO_WIFI_IS_ESP32
    if (allowInsecure || !rootCa || strlen(rootCa) == 0) {
      _tls.setInsecure();
      _lastRootCa = nullptr;
    } else if (_lastRootCa != rootCa) {
      _tls.setCACert(rootCa);
      _lastRootCa = rootCa;
    }
#else
    (void)rootCa;
    (void)allowInsecure;
#endif
  }

  Client* c = stream();
  if (!c) return false;
  c->setTimeout(timeoutMs >= 500 ? timeoutMs : 500);
  if (c->connect(host, port)) {
    return true;
  }

  Serial.print(F("[MbedoSocket] Connect failed: "));
  Serial.print(host);
  Serial.print(':');
  Serial.println(port);
#if MBEDO_WIFI_IS_ESP8266
  if (useTls) {
    char errBuf[96] = {0};
    int errCode = _tls.getLastSSLError(errBuf, sizeof(errBuf));
    Serial.print(F("[MbedoSocket] BearSSL err="));
    Serial.print(errCode);
    if (errBuf[0] != '\0') {
      Serial.print(F(" ("));
      Serial.print(errBuf);
      Serial.print(')');
    }
    Serial.print(F(", heap="));
    Serial.print(ESP.getFreeHeap());
    Serial.print(F(", time="));
    Serial.println(static_cast<unsigned long>(time(nullptr)));
  }
#endif
  return false;
#endif
}

inline void MbedoSocketClient::stop() {
  if (_customClient) {
    _customClient->stop();
    return;
  }
#if MBEDO_HAS_WIFI
  #if MBEDO_HAS_SSL_CLIENT
  _tls.stop();
  #endif
  _plain.stop();
#endif
}

inline bool MbedoSocketClient::connected() {
  Client* c = stream();
  return c && c->connected();
}

inline int MbedoSocketClient::available() {
  Client* c = stream();
  return c ? c->available() : 0;
}

inline int MbedoSocketClient::read() {
  Client* c = stream();
  return c ? c->read() : -1;
}

inline int MbedoSocketClient::read(uint8_t* buf, size_t size) {
  Client* c = stream();
  return c ? c->read(buf, size) : -1;
}

inline bool MbedoSocketClient::readExact(uint8_t* dst, size_t len, uint16_t timeoutMs) {
  size_t got = 0;
  unsigned long start = millis();
  while (got < len && millis() - start < timeoutMs) {
    int avail = available();
    if (avail > 0) {
      int n = read(dst + got, len - got);
      if (n > 0) {
        got += static_cast<size_t>(n);
        continue;
      }
    }
    if (!connected()) break;
    delay(1);
  }
  return got == len;
}

inline bool MbedoSocketClient::readLine(String& outLine, uint16_t timeoutMs) {
  outLine = "";
  unsigned long start = millis();
  while (millis() - start < timeoutMs) {
    if (available() > 0) {
      int ch = read();
      if (ch < 0) continue;
      if (ch == '\n') {
        outLine.trim();
        return true;
      }
      if (ch != '\r') {
        outLine += static_cast<char>(ch);
      }
      if (outLine.length() > 1024) {
        return false;
      }
      continue;
    }
    if (!connected()) break;
    delay(1);
  }
  return false;
}

inline bool MbedoSocketClient::writeAll(const uint8_t* data, size_t len) {
  if (!data || len == 0) return true;
  Client* c = stream();
  if (!c) return false;
  size_t sent = 0;
  while (sent < len) {
    size_t chunk = c->write(data + sent, len - sent);
    if (chunk == 0) return false;
    sent += chunk;
  }
  return true;
}

inline void MbedoSocketClient::flush() {
  Client* c = stream();
  if (c) c->flush();
}

#if MBEDO_HAS_BEARSSL
inline void MbedoSocketClient::setTlsBufferSizes(uint16_t rxBytes, uint16_t txBytes) {
  if (rxBytes >= 512 && txBytes >= 512) {
    _tls.setBufferSizes(rxBytes, txBytes);
  }
}
#endif
