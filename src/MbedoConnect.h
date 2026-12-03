#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include "MbedoConfig.h"
#include "MbedoTransport.h"
#include "MbedoAdapter.h"
#include "MbedoHttpTransport.h"

#if defined(ESP32)
  #include <Preferences.h>
#endif

typedef void (*MbedoCommandCallback)(JsonVariantConst value);
typedef void (*MbedoAnyCommandCallback)(JsonObjectConst commandDoc);

class MbedoOta;

class MbedoConnect {
  friend class MbedoOta;
public:
  MbedoConnect();
  ~MbedoConnect();

  // Helper to evaluate boolean/string/integer actuator values ("ON", 1, true, "HIGH")
  static bool isOn(JsonVariantConst value);

  // Connect using explicit Wi-Fi + device credentials passed from sketch
  bool begin(
    const char* clientId,
    const char* clientSecret,
    const char* wifiSsid,
    const char* wifiPassword,
    const char* serverUrl = MBEDO_DEFAULT_SERVER_URL
  );

  // Connect without built-in Wi-Fi (Ethernet Shield W5500, STM32, AVR, Cellular, or USB-Serial bridge)
  bool beginNoWiFi(
    const char* clientId,
    const char* clientSecret = "serial",
    const char* serverUrl = MBEDO_DEFAULT_SERVER_URL
  );

#if defined(ESP32)
  // Zero-secret mode: load client_id, client_secret, ssid, pass from ESP32 NVS Flash (Preferences)
  bool beginFromPreferences(
    const char* nvsNamespace = MBEDO_DEFAULT_NVS_NAMESPACE,
    const char* fallbackServerUrl = MBEDO_DEFAULT_SERVER_URL
  );

  // Persist credentials cleanly into ESP32 NVS Flash
  bool saveCredentials(
    const char* clientId,
    const char* clientSecret,
    const char* wifiSsid,
    const char* wifiPassword,
    const char* serverUrl = nullptr
  );

  // Wipe NVS stored credentials
  void clearCredentials();
#endif

  // Call continuously inside Arduino loop(): maintains Wi-Fi, handles USB Serial NVS provisioning, pumps transport & adapters, and runs optional background polling
  void run();

  // Non-blocking periodic timer helper
  bool every(unsigned long intervalMs);

  // Telemetry payload builders
  void clearPayload();
  void set(const char* key, float value);
  void set(const char* key, double value);
  void set(const char* key, int value);
  void set(const char* key, long value);
  void set(const char* key, bool value);
  void set(const char* key, const char* value);
  void set(const char* key, const String& value);

  // Upload accumulated telemetry over active transport and dispatch any queued Spaces/Control-Deck commands
  bool send();

  // Poll queued commands independently over active transport
  bool pollCommands();

  // Optional background command polling interval inside run() (0 = disabled, piggyback on send() only)
  void setPollInterval(unsigned long intervalMs);

  // Register a callback for a command or key (e.g. "toggle_relay", "set_speed", "fan1", "relay1")
  bool onCommand(const char* key, MbedoCommandCallback callback);

  // Register a catch-all callback for full incoming JSON command objects
  void onAnyCommand(MbedoAnyCommandCallback callback);

  // Swap northbound cloud/edge transport (nullptr restores default HTTPS transport)
  void setTransport(IMbedoTransport* transport);
  IMbedoTransport* getTransport() const;

  // Inject an external Arduino Client (EthernetClient, TinyGsmClient, WiFiClient, etc.)
  void setClient(Client* client, bool isTls = false);
  void setLinkCheck(MbedoLinkReadyCallback callback);

  // Attach a southbound protocol adapter (e.g. Modbus RTU/TCP, ESP-NOW, CAN)
  bool addAdapter(IMbedoProtocolAdapter* adapter);
  void clearAdapters();

  // Toggle persistent HTTP/TLS keep-alive on the default HTTPS transport (ESP32/ESP8266/Pico W)
  void setKeepAlive(bool enabled);

  // Tune BearSSL RX/TX TLS record buffer sizes on ESP8266 / Pico W (e.g. 1024, 1024)
  void setTlsBufferSizes(uint16_t rxBytes, uint16_t txBytes);

  // Offline telemetry ring buffer (queues failed/offline send() payloads and flushes on reconnect)
  void setOfflineBuffer(bool enabled, uint16_t flushIntervalMs = 250);
  uint8_t getOfflineQueueCount() const;
  void clearOfflineBuffer();

  // Command ACK receipts (for commands carrying requestId)
  void setAckUrl(const char* ackUrl);
  void setAutoAck(bool enabled);
  bool sendAck(const char* requestId, bool ok = true, const char* message = nullptr);
  const String& getLastRequestId() const;

  void setServerUrl(const char* serverUrl);
  void setSendTimeout(uint16_t timeoutMs);
  void setWiFiRetryInterval(unsigned long intervalMs);
  int getLastStatusCode() const;
  bool isConnected() const;
  const String& getClientId() const;

private:
  struct CommandBinding {
    String key;
    MbedoCommandCallback callback;
  };

  String _clientId;
  String _clientSecret;
  String _wifiSsid;
  String _wifiPassword;
  String _serverUrl;
  String _commandsUrl;
  String _ackUrl;
  String _nvsNamespace;
  String _lastRequestId;
  const char* _rootCa;
  Client* _customClient;
  bool _customClientIsTls;
  MbedoLinkReadyCallback _linkCheck;

  uint16_t _httpTimeoutMs;
  unsigned long _wifiRetryIntervalMs;
  unsigned long _lastWiFiRetryMs;
  unsigned long _lastEveryTickMs;
  unsigned long _pollIntervalMs;
  unsigned long _lastPollMs;
  int _lastStatusCode;
  bool _credentialsReady;
  bool _keepAlive;
  bool _autoAck;
#if defined(ESP32)
  String _serialProvBuf;
#endif

  bool _offlineBufferEnabled;
  uint16_t _offlineFlushIntervalMs;
  unsigned long _lastOfflineFlushMs;
  String* _offlineQueue;
  uint8_t _offlineHead;
  uint8_t _offlineTail;
  uint8_t _offlineCount;

  MbedoHttpTransport _defaultTransport;
  IMbedoTransport* _transport;

  IMbedoProtocolAdapter* _adapters[MBEDO_MAX_ADAPTERS];
  uint8_t _adapterCount;

#if ARDUINOJSON_VERSION_MAJOR >= 7
  JsonDocument _telemetryDoc;
#else
  StaticJsonDocument<MBEDO_JSON_DOC_SIZE> _telemetryDoc;
#endif

  CommandBinding _handlers[MBEDO_MAX_COMMAND_HANDLERS];
  uint8_t _handlerCount;
  MbedoAnyCommandCallback _anyCallback;

  void deriveCommandsUrl();
  void configureTransport();
  void connectWiFi();
  void processSerialProvisioning();
  void enqueueOffline(const String& payload);
  void flushOfflineBuffer();
  bool dispatchKey(const char* key, JsonVariantConst value);
  void dispatchCommandObject(JsonObjectConst cmdObj);
  void parseAndDispatchResponse(const String& responseBody);
};

extern MbedoConnect Mbedo;
