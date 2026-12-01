#pragma once

#include "MbedoConfig.h"
#include "MbedoTransport.h"
#include "MbedoSocketClient.h"

/**
 * Zero-dependency MQTT 3.1.1 transport (TCP :1883 or MQTTS TLS :8883) with
 * QoS 1 publish/subscribe, automatic keepalive, and retained LWT presence.
 */
class MbedoMqttTransport : public IMbedoTransport {
public:
  MbedoMqttTransport(
    const char* brokerHost,
    uint16_t port = 8883,
    bool useTls = true
  );

  const char* name() const override { return "mqtt"; }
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

  void setBroker(const char* brokerHost, uint16_t port = 8883, bool useTls = true);
  void setCredentials(const char* username, const char* password);
  void setTopics(
    const char* telemetryTopic,
    const char* commandsTopic,
    const char* statusTopic = nullptr
  );
  void setQos(uint8_t qos);
  void setKeepAliveInterval(uint16_t seconds);
  void setReconnectInterval(unsigned long intervalMs);
  void setAllowInsecure(bool allowInsecure);
  bool isBrokerConnected();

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
  bool _customTopics;
  bool _enableStatusLwt;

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

  void resolveDefaults();
  bool connectBroker();
  bool publishPacket(const String& topic, const String& payload, uint8_t qos, bool retain);
  bool subscribeTopic(const String& topic, uint8_t qos);
  bool readNextPacket(uint8_t& outPacketType, uint16_t& outPacketId);
  void processIncomingPackets();
  void enqueueMessage(const String& msg);
  bool dequeueMessage(String& outMsg);

  static size_t encodeRemainingLength(uint32_t len, uint8_t out[4]);
  bool readRemainingLength(uint32_t& outLen);
  static size_t appendMqttString(uint8_t* dst, const String& s);
};
