#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include "MbedoConfig.h"

#if defined(ESP32)
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
  #include <HTTPClient.h>
  #include <Preferences.h>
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

typedef void (*MbedoCommandCallback)(JsonVariantConst value);
typedef void (*MbedoAnyCommandCallback)(JsonObjectConst commandDoc);

class MbedoConnect {
public:
  MbedoConnect();

  // Helper to evaluate boolean/string/integer actuator values ("ON", 1, true, "HIGH")
  static bool isOn(JsonVariantConst value);

  // Connect using explicit credentials passed from sketch
  bool begin(
    const char* clientId,
    const char* clientSecret,
    const char* wifiSsid,
    const char* wifiPassword,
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

  // Call continuously inside Arduino loop(): maintains Wi-Fi, handles USB Serial NVS provisioning, and optional background polling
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

  // Upload accumulated telemetry over HTTPS and dispatch any queued Spaces/Control-Deck commands
  bool send();

  // Poll queued commands independently over HTTPS GET /api/v1/commands/pending
  bool pollCommands();

  // Optional background command polling interval inside run() (0 = disabled, piggyback on send() only)
  void setPollInterval(unsigned long intervalMs);

  // Register a callback for a command or key (e.g. "toggle_relay", "set_speed", "fan1", "relay1")
  bool onCommand(const char* key, MbedoCommandCallback callback);

  // Register a catch-all callback for full incoming JSON command objects
  void onAnyCommand(MbedoAnyCommandCallback callback);

  void setServerUrl(const char* serverUrl);
  void setSendTimeout(uint16_t timeoutMs);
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
  String _nvsNamespace;
  const char* _rootCa;

  uint16_t _httpTimeoutMs;
  unsigned long _wifiRetryIntervalMs;
  unsigned long _lastWiFiRetryMs;
  unsigned long _lastEveryTickMs;
  unsigned long _pollIntervalMs;
  unsigned long _lastPollMs;
  bool _credentialsReady;

#if ARDUINOJSON_VERSION_MAJOR >= 7
  JsonDocument _telemetryDoc;
#else
  StaticJsonDocument<1024> _telemetryDoc;
#endif

  CommandBinding _handlers[MBEDO_MAX_COMMAND_HANDLERS];
  uint8_t _handlerCount;
  MbedoAnyCommandCallback _anyCallback;

  void deriveCommandsUrl();
  void connectWiFi();
  void processSerialProvisioning();
  bool performHttpRequest(
    const String& url,
    const char* method,
    const String& requestBody,
    int& outStatusCode,
    String& outResponseBody
  );
  void dispatchCommandObject(JsonObjectConst cmdObj);
  void parseAndDispatchResponse(const String& responseBody);
};

extern MbedoConnect Mbedo;
