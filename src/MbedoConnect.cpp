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
    _pollIntervalMs(0),
    _lastPollMs(0),
    _credentialsReady(false),
    _keepAlive(MBEDO_DEFAULT_KEEP_ALIVE != 0),
    _transport(&_defaultTransport),
    _adapterCount(0),
    _handlerCount(0),
    _anyCallback(nullptr) {
  for (uint8_t i = 0; i < MBEDO_MAX_ADAPTERS; i++) {
    _adapters[i] = nullptr;
  }
  deriveCommandsUrl();
}

bool MbedoConnect::isOn(JsonVariantConst value) {
  if (value.is<bool>()) return value.as<bool>();
  if (value.is<int>() || value.is<long>()) return value.as<long>() != 0;
  String s = value.as<String>();
  s.trim();
  s.toUpperCase();
  return s == "ON" || s == "1" || s == "TRUE" || s == "HIGH";
}

void MbedoConnect::deriveCommandsUrl() {
  int idx = _serverUrl.indexOf("/api/v1/telemetry");
  if (idx >= 0) {
    _commandsUrl = _serverUrl.substring(0, idx) + "/api/v1/commands/pending";
  } else {
    _commandsUrl = MBEDO_DEFAULT_COMMANDS_URL;
  }
}

void MbedoConnect::configureTransport() {
  if (!_transport) return;
  MbedoTransportConfig cfg;
  cfg.clientId = _clientId.c_str();
  cfg.clientSecret = _clientSecret.c_str();
  cfg.serverUrl = _serverUrl.c_str();
  cfg.commandsUrl = _commandsUrl.c_str();
  cfg.rootCa = _rootCa;
  cfg.timeoutMs = _httpTimeoutMs;
  cfg.keepAlive = _keepAlive;
  _transport->begin(cfg);
}

void MbedoConnect::setTransport(IMbedoTransport* transport) {
  IMbedoTransport* next = transport ? transport : &_defaultTransport;
  if (_transport && _transport != next) {
    _transport->end();
  }
  _transport = next;
  if (_credentialsReady) {
    configureTransport();
  }
}

IMbedoTransport* MbedoConnect::getTransport() const {
  return _transport;
}

bool MbedoConnect::addAdapter(IMbedoProtocolAdapter* adapter) {
  if (!adapter || _adapterCount >= MBEDO_MAX_ADAPTERS) return false;
  for (uint8_t i = 0; i < _adapterCount; i++) {
    if (_adapters[i] == adapter) return true;
  }
  _adapters[_adapterCount++] = adapter;
  return adapter->begin(*this);
}

void MbedoConnect::clearAdapters() {
  for (uint8_t i = 0; i < MBEDO_MAX_ADAPTERS; i++) {
    _adapters[i] = nullptr;
  }
  _adapterCount = 0;
}

void MbedoConnect::setKeepAlive(bool enabled) {
  _keepAlive = enabled;
  if (_credentialsReady) {
    configureTransport();
  }
}

void MbedoConnect::setServerUrl(const char* serverUrl) {
  if (serverUrl && strlen(serverUrl) > 0) {
    _serverUrl = serverUrl;
    deriveCommandsUrl();
    if (_credentialsReady) {
      configureTransport();
    }
  }
}

void MbedoConnect::setSendTimeout(uint16_t timeoutMs) {
  _httpTimeoutMs = timeoutMs >= 500 ? timeoutMs : 500;
  if (_credentialsReady) {
    configureTransport();
  }
}

void MbedoConnect::setPollInterval(unsigned long intervalMs) {
  _pollIntervalMs = intervalMs;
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
    configureTransport();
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
    Serial.print("[MbedoConnect] Loaded NVS credentials for device: ");
    Serial.println(_clientId);
    configureTransport();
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
  if (_transport) {
    _transport->end();
  }
  Serial.println("[MbedoConnect] Cleared stored NVS credentials.");
}
#endif

void MbedoConnect::connectWiFi() {
  if (_wifiSsid.length() == 0) return;

#if defined(ESP32) || defined(ESP8266)
  WiFi.mode(WIFI_STA);
#endif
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
      Serial.print("[MbedoConnect] Invalid provision JSON: ");
      Serial.println(err.c_str());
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

  if (_credentialsReady && WiFi.status() == WL_CONNECTED && _transport) {
    _transport->loop();
    while (_transport->hasPendingPush()) {
      if (!pollCommands()) break;
    }
  }

  for (uint8_t i = 0; i < _adapterCount; i++) {
    if (_adapters[i]) {
      _adapters[i]->loop(*this);
    }
  }

  if (_pollIntervalMs > 0 && _credentialsReady && WiFi.status() == WL_CONNECTED && now - _lastPollMs >= _pollIntervalMs) {
    _lastPollMs = now;
    pollCommands();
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

void MbedoConnect::dispatchKey(const char* key, JsonVariantConst value) {
  if (!key || strlen(key) == 0) return;

  for (uint8_t i = 0; i < _handlerCount; i++) {
    if (_handlers[i].key == key && _handlers[i].callback) {
      _handlers[i].callback(value);
    }
  }

  for (uint8_t i = 0; i < _adapterCount; i++) {
    if (_adapters[i]) {
      _adapters[i]->handleCommand(key, value);
    }
  }
}

void MbedoConnect::dispatchCommandObject(JsonObjectConst cmdObj) {
  if (_anyCallback) {
    _anyCallback(cmdObj);
  }

  // 1. Dispatch named COMMAND_WRAPPER commands (e.g. {"command":"toggle_relay","params":{"state":"ON"}})
  const char* cmdName = cmdObj["command"] | (const char*)nullptr;
  if (cmdName && strlen(cmdName) > 0) {
    JsonVariantConst wrapperVal = cmdObj["params"];
    if (wrapperVal.is<JsonObjectConst>()) {
      JsonObjectConst paramsObj = wrapperVal.as<JsonObjectConst>();
      if (!paramsObj["state"].isNull()) {
        wrapperVal = paramsObj["state"];
      } else if (!paramsObj["value"].isNull()) {
        wrapperVal = paramsObj["value"];
      } else if (!paramsObj[cmdName].isNull()) {
        wrapperVal = paramsObj[cmdName];
      }
    } else if (wrapperVal.isNull()) {
      wrapperVal = cmdObj;
    }

    dispatchKey(cmdName, wrapperVal);
  }

  // 2. Dispatch direct RAW_JSON keys (e.g. {"fan1": "ON", "fan1_speed": 3})
  for (JsonPairConst kv : cmdObj) {
    const char* key = kv.key().c_str();
    if (strcmp(key, "command") == 0 || strcmp(key, "params") == 0 ||
        strcmp(key, "requestId") == 0 || strcmp(key, "timestamp") == 0) {
      continue;
    }
    if (cmdName && strcmp(key, cmdName) == 0) continue;

    dispatchKey(key, kv.value());
  }

  // 3. Dispatch inner COMMAND_WRAPPER params keys (e.g. {"command":"set_fan","params":{"fan1":"ON"}})
  if (cmdObj["params"].is<JsonObjectConst>()) {
    JsonObjectConst params = cmdObj["params"].as<JsonObjectConst>();
    for (JsonPairConst kv : params) {
      const char* key = kv.key().c_str();
      if (cmdName && strcmp(key, cmdName) == 0) continue;

      dispatchKey(key, kv.value());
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
  if (!cmds.isNull()) {
    for (JsonVariantConst item : cmds) {
      if (item.is<JsonObjectConst>()) {
        dispatchCommandObject(item.as<JsonObjectConst>());
      }
    }
    return;
  }

  if (respDoc.is<JsonObjectConst>()) {
    JsonObjectConst obj = respDoc.as<JsonObjectConst>();
    bool hasNamedCommand = !obj["command"].isNull();
    bool isPushTransport = (_transport && _transport->supportsPush());
    bool isAckEnvelope = !obj["ok"].isNull() || (strcmp(obj["type"] | "", "ack") == 0);
    if (hasNamedCommand || (isPushTransport && !isAckEnvelope)) {
      dispatchCommandObject(obj);
    }
  }
}

bool MbedoConnect::send() {
  if (!_credentialsReady || WiFi.status() != WL_CONNECTED || !_transport || !_transport->isReady()) {
    return false;
  }

  for (uint8_t i = 0; i < _adapterCount; i++) {
    if (_adapters[i]) {
      _adapters[i]->collectTelemetry(*this);
    }
  }

  _telemetryDoc["rssi"] = WiFi.RSSI();
  _telemetryDoc["uptime"] = millis() / 1000;

  String body;
  serializeJson(_telemetryDoc, body);

  int code = 0;
  String response;
  if (!_transport->sendTelemetry(body, code, response)) {
    return false;
  }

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
  if (!_credentialsReady || WiFi.status() != WL_CONNECTED || !_transport || !_transport->isReady()) {
    return false;
  }

  int code = 0;
  String response;
  if (!_transport->pollCommands(code, response)) {
    return false;
  }

  if (code >= 200 && code < 300) {
    parseAndDispatchResponse(response);
    return true;
  }
  return false;
}

MbedoConnect Mbedo;
