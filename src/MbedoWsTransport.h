#pragma once

#include "MbedoConfig.h"
#include "MbedoTransport.h"
#include "MbedoSocketClient.h"

/**
 * Zero-dependency RFC 6455 WebSocket transport (ws:// and wss://) for
 * real-time sub-50 ms bidirectional telemetry and Spaces/SCADA command push.
 */
class MbedoWsTransport : public IMbedoTransport {
public:
  explicit MbedoWsTransport(const char* wsUrl = MBEDO_DEFAULT_WS_URL);

  const char* name() const override { return "websocket"; }
  bool begin(const MbedoTransportConfig& config) override;
  void end() override;
  void loop() override;
  bool isReady() const override;
  bool supportsPush() const override { return true; }
  bool hasPendingPush() const override { return _rxCount > 0; }

  bool sendTelemetry(
    const String& payload,
    int& outStatusCode,
    String& outResponseBody
  ) override;

  bool pollCommands(
    int& outStatusCode,
    String& outResponseBody
  ) override;

  void setUrl(const char* wsUrl);
  void setPingInterval(unsigned long intervalMs);
  void setReconnectInterval(unsigned long intervalMs);
  void setAllowInsecure(bool allowInsecure);
  void setWrapTelemetry(bool wrapTelemetry);
  bool isSocketConnected();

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
  unsigned long _lastConnectAttemptMs;

  MbedoSocketClient _socket;
  String _rxQueue[MBEDO_PUSH_QUEUE_SIZE];
  uint8_t _rxHead;
  uint8_t _rxTail;
  uint8_t _rxCount;

  bool parseUrl();
  bool connectHandshake();
  bool sendFrame(uint8_t opcode, const uint8_t* data, size_t len);
  void processIncomingFrames();
  void enqueueMessage(const String& msg);
  bool dequeueMessage(String& outMsg);
};
