#pragma once

#include "MbedoTransport.h"

#if defined(ESP32)
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
  #include <HTTPClient.h>
#elif defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <WiFiClientSecure.h>
  #include <ESP8266HTTPClient.h>
#elif defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS)
  #include <WiFiS3.h>
#else
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
  #include <HTTPClient.h>
#endif

/**
 * Default HTTPS/HTTP northbound transport supporting persistent HTTP/1.1 Keep-Alive
 * on ESP32/ESP8266, BearSSL Session resumption on ESP8266, and chunked WiFiS3 reads on UNO R4 WiFi.
 */
class MbedoHttpTransport : public IMbedoTransport {
public:
  MbedoHttpTransport();
  ~MbedoHttpTransport() override;

  const char* name() const override { return "https"; }
  bool begin(const MbedoTransportConfig& config) override;
  void end() override;
  bool isReady() const override;

  bool sendTelemetry(
    const String& payload,
    int& outStatusCode,
    String& outResponseBody
  ) override;

  bool pollCommands(
    int& outStatusCode,
    String& outResponseBody
  ) override;

  bool sendAck(
    const String& ackUrl,
    const String& payload,
    int& outStatusCode,
    String& outResponseBody
  ) override;

#if defined(ESP8266)
  void setTlsBufferSizes(uint16_t rxBytes, uint16_t txBytes);
#endif

private:
  String _clientId;
  String _clientSecret;
  String _serverUrl;
  String _commandsUrl;
  const char* _rootCa;
  uint16_t _timeoutMs;
  bool _keepAlive;
  bool _configured;

#if !(defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS))
  #if defined(ESP8266)
  BearSSL::WiFiClientSecure _tlsClient;
  BearSSL::X509List* _cert;
  BearSSL::Session _tlsSession;
  #else
  WiFiClientSecure _tlsClient;
  #endif
  WiFiClient _plainClient;
  HTTPClient _http;
  bool _tlsInitialized;

  void resetConnections();
#endif

  bool performHttpRequest(
    const String& url,
    const char* method,
    const String& requestBody,
    int& outStatusCode,
    String& outResponseBody
  );
};
