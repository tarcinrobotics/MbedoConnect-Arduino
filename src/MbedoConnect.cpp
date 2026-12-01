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
    _handlerCount(0),
    _anyCallback(nullptr) {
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

void MbedoConnect::setServerUrl(const char* serverUrl) {
  if (serverUrl && strlen(serverUrl) > 0) {
    _serverUrl = serverUrl;
    deriveCommandsUrl();
  }
}

void MbedoConnect::setSendTimeout(uint16_t timeoutMs) {
  _httpTimeoutMs = timeoutMs >= 500 ? timeoutMs : 500;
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

    for (uint8_t i = 0; i < _handlerCount; i++) {
      if (_handlers[i].key == cmdName && _handlers[i].callback) {
        _handlers[i].callback(wrapperVal);
      }
    }
  }

  // 2. Dispatch direct RAW_JSON keys (e.g. {"fan1": "ON", "fan1_speed": 3})
  for (JsonPairConst kv : cmdObj) {
    const char* key = kv.key().c_str();
    if (strcmp(key, "command") == 0 || strcmp(key, "params") == 0 ||
        strcmp(key, "requestId") == 0 || strcmp(key, "timestamp") == 0) {
      continue;
    }
    if (cmdName && strcmp(key, cmdName) == 0) continue;

    for (uint8_t i = 0; i < _handlerCount; i++) {
      if (_handlers[i].key == key && _handlers[i].callback) {
        _handlers[i].callback(kv.value());
      }
    }
  }

  // 3. Dispatch inner COMMAND_WRAPPER params keys (e.g. {"command":"set_fan","params":{"fan1":"ON"}})
  if (cmdObj["params"].is<JsonObjectConst>()) {
    JsonObjectConst params = cmdObj["params"].as<JsonObjectConst>();
    for (JsonPairConst kv : params) {
      const char* key = kv.key().c_str();
      if (cmdName && strcmp(key, cmdName) == 0) continue;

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

bool MbedoConnect::performHttpRequest(
  const String& url,
  const char* method,
  const String& requestBody,
  int& outStatusCode,
  String& outResponseBody
) {
  outStatusCode = 0;
  outResponseBody = "";
  bool useHttps = url.startsWith("https://");

#if defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS)
  // Minimal HTTP/1.1 transport for Arduino UNO R4 WiFi (WiFiS3) without external HTTPClient library
  int schemeIdx = url.indexOf("://");
  if (schemeIdx < 0) return false;
  String rest = url.substring(schemeIdx + 3);
  int slashIdx = rest.indexOf('/');
  String hostPort = slashIdx >= 0 ? rest.substring(0, slashIdx) : rest;
  String path = slashIdx >= 0 ? rest.substring(slashIdx) : "/";

  String host = hostPort;
  uint16_t port = useHttps ? 443 : 80;
  int colonIdx = hostPort.indexOf(':');
  if (colonIdx >= 0) {
    host = hostPort.substring(0, colonIdx);
    port = static_cast<uint16_t>(hostPort.substring(colonIdx + 1).toInt());
  }

  WiFiSSLClient sslClient;
  WiFiClient plainClient;
  Client* transport = useHttps ? static_cast<Client*>(&sslClient) : static_cast<Client*>(&plainClient);
  transport->setTimeout(_httpTimeoutMs);

  if (!transport->connect(host.c_str(), port)) {
    Serial.println("[MbedoConnect] Failed to open connection.");
    return false;
  }

  transport->print(method);
  transport->print(" ");
  transport->print(path);
  // HTTP/1.0 avoids Transfer-Encoding: chunked framing on raw WiFiClient sockets
  transport->println(" HTTP/1.0");
  transport->print("Host: ");
  transport->println(hostPort);
  transport->print("x-client-id: ");
  transport->println(_clientId);
  transport->print("x-client-secret: ");
  transport->println(_clientSecret);
  transport->println("Connection: close");
  if (requestBody.length() > 0) {
    transport->println("Content-Type: application/json");
    transport->print("Content-Length: ");
    transport->println(requestBody.length());
  }
  transport->println();
  if (requestBody.length() > 0) {
    transport->print(requestBody);
  }

  unsigned long start = millis();
  while (transport->connected() && !transport->available() && millis() - start < _httpTimeoutMs) {
    delay(10);
  }

  String statusLine = transport->readStringUntil('\n');
  statusLine.trim();
  int sp1 = statusLine.indexOf(' ');
  if (sp1 >= 0) {
    outStatusCode = statusLine.substring(sp1 + 1).toInt();
  }

  // Skip response headers
  while (transport->connected() || transport->available()) {
    String headerLine = transport->readStringUntil('\n');
    headerLine.trim();
    if (headerLine.length() == 0) break;
  }

  while (transport->connected() || transport->available()) {
    while (transport->available()) {
      outResponseBody += static_cast<char>(transport->read());
    }
    if (millis() - start >= _httpTimeoutMs) break;
    delay(2);
  }
  transport->stop();
  return outStatusCode > 0;
#else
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
    begun = http.begin(tlsClient, url);
  } else {
    begun = http.begin(plainClient, url);
  }

  if (!begun) {
    Serial.println("[MbedoConnect] Failed to open connection.");
    return false;
  }

  http.addHeader("x-client-id", _clientId);
  http.addHeader("x-client-secret", _clientSecret);
  if (requestBody.length() > 0) {
    http.addHeader("Content-Type", "application/json");
  }

  outStatusCode = strcmp(method, "POST") == 0 ? http.POST(requestBody) : http.GET();
  outResponseBody = outStatusCode > 0 ? http.getString() : String();
  http.end();
  return outStatusCode > 0;
#endif
}

bool MbedoConnect::send() {
  if (!_credentialsReady || WiFi.status() != WL_CONNECTED) {
    return false;
  }

  _telemetryDoc["rssi"] = WiFi.RSSI();
  _telemetryDoc["uptime"] = millis() / 1000;

  String body;
  serializeJson(_telemetryDoc, body);

  int code = 0;
  String response;
  if (!performHttpRequest(_serverUrl, "POST", body, code, response)) {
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
  if (!_credentialsReady || WiFi.status() != WL_CONNECTED) {
    return false;
  }

  int code = 0;
  String response;
  if (!performHttpRequest(_commandsUrl, "GET", "", code, response)) {
    return false;
  }

  if (code >= 200 && code < 300) {
    parseAndDispatchResponse(response);
    return true;
  }
  return false;
}

MbedoConnect Mbedo;
