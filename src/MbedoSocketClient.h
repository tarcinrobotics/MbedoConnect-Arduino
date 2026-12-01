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
 * Cross-board TCP / TLS Client wrapper shared by WebSocket and MQTT transports.
 * Supports ESP32 (WiFiClientSecure), ESP8266 (BearSSL), and Arduino UNO R4 WiFi (WiFiSSLClient).
 */
class MbedoSocketClient {
public:
  MbedoSocketClient();
  ~MbedoSocketClient();

  bool connect(
    const char* host,
    uint16_t port,
    bool useTls,
    const char* rootCa,
    uint16_t timeoutMs,
    bool allowInsecure = false
  );

  void stop();
  bool connected();
  int available();
  int read();
  int read(uint8_t* buf, size_t size);
  bool readExact(uint8_t* dst, size_t len, uint16_t timeoutMs);
  bool readLine(String& outLine, uint16_t timeoutMs);
  bool writeAll(const uint8_t* data, size_t len);
  void flush();
  Client* stream();

private:
#if defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS)
  WiFiSSLClient _tls;
#elif defined(ESP8266)
  BearSSL::WiFiClientSecure _tls;
  BearSSL::X509List* _cert;
  const char* _lastRootCa;
#else
  WiFiClientSecure _tls;
  const char* _lastRootCa;
#endif
  WiFiClient _plain;
  bool _useTls;
};
