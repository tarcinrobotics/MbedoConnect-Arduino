#pragma once

#include <Arduino.h>

#if defined(ESP32)
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
#elif defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <WiFiClientSecure.h>
#elif defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS)
  #include <WiFiS3.h>
#else
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
#endif

/**
 * Header-only cross-board TCP / TLS Client wrapper shared by WebSocket and MQTT transports.
 * Supports ESP32 (WiFiClientSecure), ESP8266 (BearSSL), and Arduino UNO R4 WiFi (WiFiSSLClient).
 */
class MbedoSocketClient {
public:
  inline MbedoSocketClient();
  inline ~MbedoSocketClient();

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

#if defined(ESP8266)
  inline void setTlsBufferSizes(uint16_t rxBytes, uint16_t txBytes);
#endif

private:
#if defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS)
  WiFiSSLClient _tls;
#elif defined(ESP8266)
  BearSSL::WiFiClientSecure _tls;
  BearSSL::X509List* _cert;
  BearSSL::Session _tlsSession;
  const char* _lastRootCa;
#else
  WiFiClientSecure _tls;
  const char* _lastRootCa;
#endif
  WiFiClient _plain;
  bool _useTls;
};

inline MbedoSocketClient::MbedoSocketClient()
  :
#if defined(ESP8266)
    _cert(nullptr),
    _lastRootCa(nullptr),
#elif !(defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS))
    _lastRootCa(nullptr),
#endif
    _useTls(false) {}

inline MbedoSocketClient::~MbedoSocketClient() {
  stop();
#if defined(ESP8266)
  delete _cert;
  _cert = nullptr;
#endif
}

inline Client* MbedoSocketClient::stream() {
  return _useTls ? static_cast<Client*>(&_tls) : static_cast<Client*>(&_plain);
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
  if (!host || strlen(host) == 0 || WiFi.status() != WL_CONNECTED) {
    return false;
  }

  if (useTls) {
#if defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS)
    (void)rootCa;
    (void)allowInsecure;
#elif defined(ESP8266)
    _tls.setSession(&_tlsSession);
    bool hasRootCa = (rootCa != nullptr) &&
      ((reinterpret_cast<uintptr_t>(rootCa) >= 0x40200000UL
          ? pgm_read_byte(rootCa)
          : *rootCa) != '\0');
    if (allowInsecure || !hasRootCa) {
      _tls.setInsecure();
      _lastRootCa = nullptr;
    } else if (_lastRootCa != rootCa || !_cert) {
      delete _cert;
      _cert = new BearSSL::X509List(rootCa);
      _tls.setTrustAnchors(_cert);
      _lastRootCa = rootCa;
    }
#else
    if (allowInsecure || !rootCa || strlen(rootCa) == 0) {
      _tls.setInsecure();
      _lastRootCa = nullptr;
    } else if (_lastRootCa != rootCa) {
      _tls.setCACert(rootCa);
      _lastRootCa = rootCa;
    }
#endif
  }

  Client* c = stream();
  c->setTimeout(timeoutMs >= 500 ? timeoutMs : 500);
  if (c->connect(host, port)) {
    return true;
  }

  Serial.print(F("[MbedoSocket] Connect failed: "));
  Serial.print(host);
  Serial.print(':');
  Serial.println(port);
#if defined(ESP8266)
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
}

inline void MbedoSocketClient::stop() {
  _tls.stop();
  _plain.stop();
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

#if defined(ESP8266)
inline void MbedoSocketClient::setTlsBufferSizes(uint16_t rxBytes, uint16_t txBytes) {
  if (rxBytes >= 512 && txBytes >= 512) {
    _tls.setBufferSizes(rxBytes, txBytes);
  }
}
#endif
