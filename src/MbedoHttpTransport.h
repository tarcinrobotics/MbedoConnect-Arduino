#pragma once

#include "MbedoBoard.h"
#include "MbedoTransport.h"

/**
 * Default HTTPS/HTTP northbound transport supporting:
 *   - Native HTTP/1.1 Keep-Alive on ESP32, ESP8266 (BearSSL), and Raspberry Pi Pico W (BearSSL)
 *   - Native WiFiSSLClient HTTP/1.0 on UNO R4 WiFi, Nano 33 IoT / MKR WiFi 1010, GIGA/Portenta, and VEGA ARIES IoT v2.0
 *   - Injected Client* HTTP/1.0 for Ethernet (W5100/W5500), STM32, AVR, ESP-AT, and Cellular (TinyGSM)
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

#if MBEDO_HAS_BEARSSL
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

  Client* _customClient;
  bool _customClientIsTls;
  MbedoLinkReadyCallback _linkReady;

#if MBEDO_HAS_NATIVE_HTTPCLIENT
  #if MBEDO_HAS_BEARSSL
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

  bool performViaClient(
    Client* client,
    const String& host,
    uint16_t port,
    const String& hostPort,
    const String& path,
    const char* method,
    const String& requestBody,
    int& outStatusCode,
    String& outResponseBody
  );

  bool performHttpRequest(
    const String& url,
    const char* method,
    const String& requestBody,
    int& outStatusCode,
    String& outResponseBody
  );
};
