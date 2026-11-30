#include "MbedoConnect.h"
#include "MbedoCerts.h"

MbedoConnect::MbedoConnect()
  : _serverUrl(MBEDO_DEFAULT_SERVER_URL),
    _nvsNamespace(MBEDO_DEFAULT_NVS_NAMESPACE),
    _rootCa(MBEDO_ROOT_CA_PEM),
    _httpTimeoutMs(5000),
    _wifiRetryIntervalMs(10000),
    _lastWiFiRetryMs(0),
    _lastEveryTickMs(0),
    _credentialsReady(false),
    _handlerCount(0),
    _anyCallback(nullptr) {
  deriveCommandsUrl();
}

void MbedoConnect::deriveCommandsUrl() {
  int idx = _serverUrl.indexOf("/api/v1/telemetry");
  if (idx >= 0) {
    _commandsUrl = _serverUrl.substring(0, idx) + "/api/v1/commands/pending";
  } else {
    _commandsUrl = MBEDO_DEFAULT_COMMANDS_URL;
  }
}

void MbedoConnect::setServerUrl(const char* serverUrl) {
  if (serverUrl && strlen(serverUrl) > 0) {
    _serverUrl = serverUrl;
    deriveCommandsUrl();
  }
}

void MbedoConnect::setSendTimeout(uint16_t timeoutMs) {
  _httpTimeoutMs = timeoutMs >= 500 ? timeoutMs : 500;
}

bool MbedoConnect::isConnected() const {
  return WiFi.status() == WL_CONNECTED;
}

const String& MbedoConnect::getClientId() const {
  return _clientId;
}

bool MbedoConnect::begin(
  const char* clientId,
  const char* clientSecret,
  const char* wifiSsid,
  const char* wifiPassword,
  const char* serverUrl
) {
  _clientId = clientId ? clientId : "";
  _clientSecret = clientSecret ? clientSecret : "";
  _wifiSsid = wifiSsid ? wifiSsid : "";
  _wifiPassword = wifiPassword ? wifiPassword : "";
  if (serverUrl && strlen(serverUrl) > 0) {
    _serverUrl = serverUrl;
    deriveCommandsUrl();
  }

  _credentialsReady = (_clientId.length() > 0 && _clientSecret.length() > 0 && _wifiSsid.length() > 0);
  if (_credentialsReady) {
    connectWiFi();
  } else {
    Serial.println("[MbedoConnect] Warning: missing credentials.");
  }
  return _credentialsReady;
}

#if defined(ESP32)
bool MbedoConnect::beginFromPreferences(const char* nvsNamespace, const char* fallbackServerUrl) {
  if (nvsNamespace && strlen(nvsNamespace) > 0) {
    _nvsNamespace = nvsNamespace;
  }

  Preferences prefs;
  if (!prefs.begin(_nvsNamespace.c_str(), true)) {
    Serial.println("[MbedoConnect] Failed to open NVS Preferences.");
    return false;
  }

  _clientId = prefs.getString("client_id", "");
  _clientSecret = prefs.getString("client_secret", "");
  _wifiSsid = prefs.getString("ssid", "");
  _wifiPassword = prefs.getString("pass", "");
  String storedUrl = prefs.getString("server_url", "");
  prefs.end();

  if (storedUrl.length() > 0) {
    _serverUrl = storedUrl;
  } else if (fallbackServerUrl && strlen(fallbackServerUrl) > 0) {
    _serverUrl = fallbackServerUrl;
  }
  deriveCommandsUrl();

  _credentialsReady = (_clientId.length() > 0 && _clientSecret.length() > 0 && _wifiSsid.length() > 0);
  if (_credentialsReady) {
    Serial.printf("[MbedoConnect] Loaded NVS credentials for device: %s\n", _clientId.c_str());
    connectWiFi();
  } else {
    Serial.println("[MbedoConnect] No NVS credentials stored yet. Use WebSerial 'Provision to ESP32 NVS' or send MBEDO_PROVISION:{...}");
  }
  return _credentialsReady;
}

bool MbedoConnect::saveCredentials(
  const char* clientId,
  const char* clientSecret,
  const char* wifiSsid,
  const char* wifiPassword,
  const char* serverUrl
) {
  Preferences prefs;
  if (!prefs.begin(_nvsNamespace.c_str(), false)) {
    return false;
  }
  if (clientId) prefs.putString("client_id", clientId);
  if (clientSecret) prefs.putString("client_secret", clientSecret);
  if (wifiSsid) prefs.putString("ssid", wifiSsid);
  if (wifiPassword) prefs.putString("pass", wifiPassword);
  if (serverUrl && strlen(serverUrl) > 0) prefs.putString("server_url", serverUrl);
  prefs.end();
  return true;
}

void MbedoConnect::clearCredentials() {
  Preferences prefs;
  if (prefs.begin(_nvsNamespace.c_str(), false)) {
    prefs.clear();
    prefs.end();
  }
  _credentialsReady = false;
  Serial.println("[MbedoConnect] Cleared stored NVS credentials.");
}
#endif

void MbedoConnect::connectWiFi() {
  if (_wifiSsid.length() == 0) return;

  WiFi.mode(WIFI_STA);
#if defined(ESP32)
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
#endif
  WiFi.begin(_wifiSsid.c_str(), _wifiPassword.c_str());

  Serial.print("[MbedoConnect] Connecting WiFi");
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
    delay(350);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("\n[MbedoConnect] Online (");
    Serial.print(WiFi.localIP());
    Serial.print(") -> ");
    Serial.println(_clientId);
#if defined(ESP8266)
    // BearSSL X.509 certificate verification requires valid system epoch time
    if (time(nullptr) < 100000) {
      configTime(0, 0, "pool.ntp.org", "time.nist.gov");
      unsigned long ntpWait = millis();
      while (time(nullptr) < 100000 && millis() - ntpWait < 4000) {
        delay(100);
      }
    }
#endif
  } else {
    Serial.println("\n[MbedoConnect] WiFi pending; will retry cleanly in run().");
  }
}

void MbedoConnect::processSerialProvisioning() {
#if defined(ESP32)
  if (!Serial.available()) return;

  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;

  if (line == "MBEDO_CLEAR_PREFS") {
    clearCredentials();
    return;
  }

  if (line.startsWith("MBEDO_PROVISION:")) {
    String jsonPart = line.substring(strlen("MBEDO_PROVISION:"));
#if ARDUINOJSON_VERSION_MAJOR >= 7
    JsonDocument doc;
#else
    StaticJsonDocument<512> doc;
#endif
    DeserializationError err = deserializeJson(doc, jsonPart);
    if (err) {
      Serial.printf("[MbedoConnect] Invalid provision JSON: %s\n", err.c_str());
      return;
    }

    const char* id = doc["id"] | doc["clientId"] | "";
    const char* secret = doc["secret"] | doc["clientSecret"] | "";
    const char* ssid = doc["ssid"] | "";
    const char* pass = doc["pass"] | doc["password"] | "";
    const char* url = doc["serverUrl"] | "";

    if (strlen(id) == 0 || strlen(secret) == 0 || strlen(ssid) == 0) {
      Serial.println("[MbedoConnect] Provision payload must include id, secret, and ssid.");
      return;
    }

    if (saveCredentials(id, secret, ssid, pass, strlen(url) > 0 ? url : nullptr)) {
      Serial.println("[MbedoConnect] Saved credentials to NVS flash. Connecting...");
      beginFromPreferences(_nvsNamespace.c_str());
    }
  }
#endif
}

void MbedoConnect::run() {
  processSerialProvisioning();

  unsigned long now = millis();
  if (_credentialsReady && WiFi.status() != WL_CONNECTED && now - _lastWiFiRetryMs >= _wifiRetryIntervalMs) {
    _lastWiFiRetryMs = now;
    Serial.println("[MbedoConnect] Reconnecting WiFi...");
#if defined(ESP32) || defined(ESP8266)
    WiFi.reconnect();
#else
    WiFi.begin(_wifiSsid.c_str(), _wifiPassword.c_str());
#endif
  }
}

bool MbedoConnect::every(unsigned long intervalMs) {
  unsigned long now = millis();
  if (now - _lastEveryTickMs >= intervalMs) {
    _lastEveryTickMs = now;
    return true;
  }
  return false;
}

void MbedoConnect::clearPayload() {
  _telemetryDoc.clear();
}

void MbedoConnect::set(const char* key, float value) { _telemetryDoc[key] = value; }
void MbedoConnect::set(const char* key, double value) { _telemetryDoc[key] = value; }
void MbedoConnect::set(const char* key, int value) { _telemetryDoc[key] = value; }
void MbedoConnect::set(const char* key, long value) { _telemetryDoc[key] = value; }
void MbedoConnect::set(const char* key, bool value) { _telemetryDoc[key] = value; }
void MbedoConnect::set(const char* key, const char* value) { _telemetryDoc[key] = value; }
void MbedoConnect::set(const char* key, const String& value) { _telemetryDoc[key] = value; }

bool MbedoConnect::onCommand(const char* key, MbedoCommandCallback callback) {
  if (!key || !callback || _handlerCount >= MBEDO_MAX_COMMAND_HANDLERS) return false;
  for (uint8_t i = 0; i < _handlerCount; i++) {
    if (_handlers[i].key == key) {
      _handlers[i].callback = callback;
      return true;
    }
  }
  _handlers[_handlerCount].key = key;
  _handlers[_handlerCount].callback = callback;
  _handlerCount++;
  return true;
}

void MbedoConnect::onAnyCommand(MbedoAnyCommandCallback callback) {
  _anyCallback = callback;
}

void MbedoConnect::dispatchCommandObject(JsonObjectConst cmdObj) {
  if (_anyCallback) {
    _anyCallback(cmdObj);
  }

  // Handle direct RAW_JSON keys (e.g. {"fan1": "ON", "fan1_speed": 3})
  for (JsonPairConst kv : cmdObj) {
    const char* key = kv.key().c_str();
    for (uint8_t i = 0; i < _handlerCount; i++) {
      if (_handlers[i].key == key && _handlers[i].callback) {
        _handlers[i].callback(kv.value());
      }
    }
  }

  // Also unpack nested COMMAND_WRAPPER params ({"command":"set_fan","params":{"speed":100}})
  if (cmdObj["params"].is<JsonObjectConst>()) {
    JsonObjectConst params = cmdObj["params"].as<JsonObjectConst>();
    for (JsonPairConst kv : params) {
      const char* key = kv.key().c_str();
      for (uint8_t i = 0; i < _handlerCount; i++) {
        if (_handlers[i].key == key && _handlers[i].callback) {
          _handlers[i].callback(kv.value());
        }
      }
    }
  }
}

void MbedoConnect::parseAndDispatchResponse(const String& responseBody) {
  if (responseBody.length() == 0) return;

#if ARDUINOJSON_VERSION_MAJOR >= 7
  JsonDocument respDoc;
#else
  StaticJsonDocument<1024> respDoc;
#endif
  if (deserializeJson(respDoc, responseBody)) {
    return;
  }

  JsonArrayConst cmds = respDoc["commands"].as<JsonArrayConst>();
  if (cmds.isNull()) return;

  for (JsonVariantConst item : cmds) {
    if (item.is<JsonObjectConst>()) {
      dispatchCommandObject(item.as<JsonObjectConst>());
    }
  }
}

bool MbedoConnect::send() {
  if (!_credentialsReady || WiFi.status() != WL_CONNECTED) {
    return false;
  }

  _telemetryDoc["rssi"] = WiFi.RSSI();
  _telemetryDoc["uptime"] = millis() / 1000;

  String body;
  serializeJson(_telemetryDoc, body);

  bool useHttps = _serverUrl.startsWith("https://");
#if defined(ESP8266)
  BearSSL::WiFiClientSecure tlsClient;
  BearSSL::X509List cert(_rootCa);
#else
  WiFiClientSecure tlsClient;
#endif
  WiFiClient plainClient;
  HTTPClient http;
  http.setTimeout(_httpTimeoutMs);

  bool begun = false;
  if (useHttps) {
#if defined(ESP8266)
    tlsClient.setTrustAnchors(&cert);
#else
    tlsClient.setCACert(_rootCa);
#endif
    begun = http.begin(tlsClient, _serverUrl);
  } else {
    begun = http.begin(plainClient, _serverUrl);
  }

  if (!begun) {
    Serial.println("[MbedoConnect] Failed to open connection.");
    return false;
  }

  http.addHeader("Content-Type", "application/json");
  http.addHeader("x-client-id", _clientId);
  http.addHeader("x-client-secret", _clientSecret);

  int code = http.POST(body);
  String response = code > 0 ? http.getString() : String();
  http.end();

  if (code >= 200 && code < 300) {
    parseAndDispatchResponse(response);
    clearPayload();
    return true;
  }

  Serial.print("[MbedoConnect] Upload failed (HTTP ");
  Serial.print(code);
  Serial.print("): ");
  Serial.println(response);
  return false;
}

bool MbedoConnect::pollCommands() {
  if (!_credentialsReady || WiFi.status() != WL_CONNECTED) {
    return false;
  }

  bool useHttps = _commandsUrl.startsWith("https://");
#if defined(ESP8266)
  BearSSL::WiFiClientSecure tlsClient;
  BearSSL::X509List cert(_rootCa);
#else
  WiFiClientSecure tlsClient;
#endif
  WiFiClient plainClient;
  HTTPClient http;
  http.setTimeout(_httpTimeoutMs);

  bool begun = false;
  if (useHttps) {
#if defined(ESP8266)
    tlsClient.setTrustAnchors(&cert);
#else
    tlsClient.setCACert(_rootCa);
#endif
    begun = http.begin(tlsClient, _commandsUrl);
  } else {
    begun = http.begin(plainClient, _commandsUrl);
  }

  if (!begun) return false;

  http.addHeader("x-client-id", _clientId);
  http.addHeader("x-client-secret", _clientSecret);

  int code = http.GET();
  String response = code > 0 ? http.getString() : String();
  http.end();

  if (code >= 200 && code < 300) {
    parseAndDispatchResponse(response);
    return true;
  }
  return false;
}

MbedoConnect Mbedo;
