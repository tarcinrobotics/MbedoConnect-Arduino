#pragma once

#include <Arduino.h>
#include "MbedoBoard.h"

/**
 * Connection parameters passed by MbedoConnect to any northbound IMbedoTransport.
 */
struct MbedoTransportConfig {
  const char* clientId;
  const char* clientSecret;
  const char* serverUrl;
  const char* commandsUrl;
  const char* rootCa;
  uint16_t timeoutMs;
  bool keepAlive;
  Client* customClient;
  bool customClientIsTls;
  MbedoLinkReadyCallback linkReady;
};

/**
 * Abstract northbound transport (HTTPS, WebSocket, MQTT, CoAP, etc.)
 * connecting MbedoConnect to the Mbedo Connect backend or edge gateway.
 */
class IMbedoTransport {
public:
  virtual ~IMbedoTransport() {}

  virtual const char* name() const = 0;
  virtual bool begin(const MbedoTransportConfig& config) = 0;
  virtual void end() {}
  virtual void loop() {}
  virtual bool isReady() const = 0;

  virtual bool sendTelemetry(
    const String& payload,
    int& outStatusCode,
    String& outResponseBody
  ) = 0;

  virtual bool pollCommands(
    int& outStatusCode,
    String& outResponseBody
  ) = 0;

  virtual bool sendAck(
    const String& ackUrl,
    const String& payload,
    int& outStatusCode,
    String& outResponseBody
  ) {
    (void)ackUrl;
    if (supportsPush()) {
      return sendTelemetry(payload, outStatusCode, outResponseBody);
    }
    outStatusCode = 0;
    outResponseBody = "";
    return false;
  }

  virtual bool supportsPush() const { return false; }
  virtual bool hasPendingPush() const { return false; }
  // Return true for link-independent transports (e.g. Serial bridge, LoRa) that do not use Wi-Fi/Ethernet.
  virtual bool managesOwnLink() const { return false; }
  virtual void setTlsBufferSizes(uint16_t rxBytes, uint16_t txBytes) {
    (void)rxBytes;
    (void)txBytes;
  }
};
