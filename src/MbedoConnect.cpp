#define MBEDO_COMPILING_CORE_CPP 1
#include "MbedoConnect.h"
#include "MbedoCerts.h"

namespace {
const MbedoWifiOps* gMbedoWifiOps = nullptr;
}  // namespace

const MbedoWifiOps* mbedoGetWifiOps() {
  return gMbedoWifiOps;
}

void mbedoRegisterWifiOps(const MbedoWifiOps* ops) {
  if (ops) {
    gMbedoWifiOps = ops;
  }
}

const char MBEDO_ROOT_CA_PEM[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
MIICCTCCAY6gAwIBAgINAgPlwGjvYxqccpBQUjAKBggqhkjOPQQDAzBHMQswCQYD
VQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2VzIExMQzEUMBIG
A1UEAxMLR1RTIFJvb3QgUjQwHhcNMTYwNjIyMDAwMDAwWhcNMzYwNjIyMDAwMDAw
WjBHMQswCQYDVQQGEwJVUzEiMCAGA1UEChMZR29vZ2xlIFRydXN0IFNlcnZpY2Vz
IExMQzEUMBIGA1UEAxMLR1RTIFJvb3QgUjQwdjAQBgcqhkjOPQIBBgUrgQQAIgNi
AATzdHOnaItgrkO4NcWBMHtLSZ37wWHO5t5GvWvVYRg1rkDdc/eJkTBa6zzuhXyi
QHY7qca4R9gq55KRanPpsXI5nymfopjTX15YhmUPoYRlBtHci8nHc8iMai/lxKvR
HYqjQjBAMA4GA1UdDwEB/wQEAwIBhjAPBgNVHRMBAf8EBTADAQH/MB0GA1UdDgQW
BBSATNbrdP9JNqPV2Py1PsVq8JQdjDAKBggqhkjOPQQDAwNpADBmAjEA6ED/g94D
9J+uHXqnLrmvT/aDHQ4thQEd0dlq7A/Cr8deVl5c1RxYIigL9zC2L7F8AjEA8GE8
p/SgguMh1YQdc4acLa/KNJvxn7kjNuK8YAOdgLOaVsjh4rsUecrNIdSUtUlD
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
)EOF";

MbedoConnect::MbedoConnect()
  : _serverUrl(MBEDO_DEFAULT_SERVER_URL),
    _ackUrl(MBEDO_DEFAULT_ACK_URL),
    _nvsNamespace(MBEDO_DEFAULT_NVS_NAMESPACE),
    _rootCa(MBEDO_ROOT_CA_PEM),
    _customClient(nullptr),
    _customClientIsTls(false),
    _linkCheck(nullptr),
    _httpTimeoutMs(5000),
    _wifiRetryIntervalMs(10000),
    _lastWiFiRetryMs(0),
    _lastEveryTickMs(0),
    _pollIntervalMs(0),
    _lastPollMs(0),
    _lastStatusCode(0),
    _credentialsReady(false),
    _keepAlive(MBEDO_DEFAULT_KEEP_ALIVE != 0),
    _autoAck(false),
    _offlineBufferEnabled(false),
    _offlineFlushIntervalMs(250),
    _lastOfflineFlushMs(0),
    _offlineQueue(nullptr),
    _offlineHead(0),
    _offlineTail(0),
    _offlineCount(0),
    _transport(&_defaultTransport),
    _adapterCount(0),
    _handlerCount(0),
    _anyCallback(nullptr) {
  for (uint8_t i = 0; i < MBEDO_MAX_ADAPTERS; i++) {
    _adapters[i] = nullptr;
  }
  deriveCommandsUrl();
}

MbedoConnect::~MbedoConnect() {
  delete[] _offlineQueue;
  _offlineQueue = nullptr;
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
  int idx = _serverUrl.indexOf(F("/api/v1/telemetry"));
  if (idx >= 0) {
    String base = _serverUrl.substring(0, idx);
    _commandsUrl = "";
    _commandsUrl.reserve(base.length() + 24);
    _commandsUrl += base;
    _commandsUrl += F("/api/v1/commands/pending");

    _ackUrl = "";
    _ackUrl.reserve(base.length() + 20);
    _ackUrl += base;
    _ackUrl += F("/api/v1/commands/ack");
  } else {
    _commandsUrl = MBEDO_DEFAULT_COMMANDS_URL;
    _ackUrl = MBEDO_DEFAULT_ACK_URL;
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
  cfg.customClient = _customClient;
  cfg.customClientIsTls = _customClientIsTls;
  cfg.linkReady = _linkCheck;
  _transport->begin(cfg);
}

void MbedoConnect::setClient(Client* client, bool isTls) {
  _customClient = client;
  _customClientIsTls = isTls;
  if (_credentialsReady) {
    configureTransport();
  }
}

void MbedoConnect::setLinkCheck(MbedoLinkReadyCallback callback) {
  _linkCheck = callback;
  if (_credentialsReady) {
    configureTransport();
  }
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

void MbedoConnect::setTlsBufferSizes(uint16_t rxBytes, uint16_t txBytes) {
  _defaultTransport.setTlsBufferSizes(rxBytes, txBytes);
  if (_transport && _transport != &_defaultTransport) {
    _transport->setTlsBufferSizes(rxBytes, txBytes);
  }
}

void MbedoConnect::setOfflineBuffer(bool enabled, uint16_t flushIntervalMs) {
  _offlineBufferEnabled = enabled;
  _offlineFlushIntervalMs = flushIntervalMs >= 50 ? flushIntervalMs : 50;
  if (enabled && !_offlineQueue) {
    _offlineQueue = new String[MBEDO_OFFLINE_QUEUE_SIZE];
  } else if (!enabled && _offlineQueue) {
    clearOfflineBuffer();
    delete[] _offlineQueue;
    _offlineQueue = nullptr;
  }
}

uint8_t MbedoConnect::getOfflineQueueCount() const {
  return _offlineCount;
}

void MbedoConnect::clearOfflineBuffer() {
  if (_offlineQueue) {
    for (uint8_t i = 0; i < MBEDO_OFFLINE_QUEUE_SIZE; i++) {
      _offlineQueue[i] = "";
    }
  }
  _offlineHead = 0;
  _offlineTail = 0;
  _offlineCount = 0;
}

void MbedoConnect::setAckUrl(const char* ackUrl) {
  if (ackUrl && strlen(ackUrl) > 0) {
    _ackUrl = ackUrl;
  }
}

void MbedoConnect::setAutoAck(bool enabled) {
  _autoAck = enabled;
}

const String& MbedoConnect::getLastRequestId() const {
  return _lastRequestId;
}

bool MbedoConnect::sendAck(const char* requestId, bool ok, const char* message) {
  if (!requestId || strlen(requestId) == 0) return false;
  if (!_credentialsReady || !isConnected() || !_transport || !_transport->isReady()) {
    return false;
  }

#if ARDUINOJSON_VERSION_MAJOR >= 7
  JsonDocument ackDoc;
#else
  StaticJsonDocument<256> ackDoc;
#endif
  ackDoc["type"] = "ack";
  ackDoc["requestId"] = requestId;
  ackDoc["ok"] = ok;
  if (message && strlen(message) > 0) {
    ackDoc["message"] = message;
  }

  String body;
  serializeJson(ackDoc, body);

  int code = 0;
  String response;
  if (!_transport->sendAck(_ackUrl, body, code, response)) {
    return false;
  }
  return code >= 200 && code < 300;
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

void MbedoConnect::setWiFiRetryInterval(unsigned long intervalMs) {
  _wifiRetryIntervalMs = intervalMs >= 1000 ? intervalMs : 1000;
}

int MbedoConnect::getLastStatusCode() const {
  return _lastStatusCode;
}

void MbedoConnect::setPollInterval(unsigned long intervalMs) {
  _pollIntervalMs = intervalMs;
}

bool MbedoConnect::isConnected() const {
  if (_linkCheck) return _linkCheck();
  if (_customClient) return true;
  if (_transport && (_transport->managesOwnLink() || strcmp(_transport->name(), "serial") == 0)) {
    return _transport->isReady();
  }
  return mbedoCheckDefaultLinkReady();
}

const String& MbedoConnect::getClientId() const {
  return _clientId;
}

bool MbedoConnect::beginNoWiFi(
  const char* clientId,
  const char* clientSecret,
  const char* serverUrl
) {
  _clientId = clientId ? clientId : "";
  _clientSecret = (clientSecret && strlen(clientSecret) > 0) ? clientSecret : "serial";
  _wifiSsid = "";
  _wifiPassword = "";
  if (serverUrl && strlen(serverUrl) > 0) {
    _serverUrl = serverUrl;
    deriveCommandsUrl();
  }

  _credentialsReady = (_clientId.length() > 0 && _clientSecret.length() > 0);
  if (_credentialsReady) {
    configureTransport();
  } else {
    Serial.println(F("[MbedoConnect] Warning: missing device clientId."));
  }
  return _credentialsReady;
}

bool MbedoConnect::begin(
  const char* clientId,
  const char* clientSecret,
  const char* wifiSsid,
  const char* wifiPassword,
  const char* serverUrl
) {
  if (!mbedoGetWifiOps()) {
    (void)wifiSsid;
    (void)wifiPassword;
    return beginNoWiFi(clientId, clientSecret, serverUrl);
  }
  _clientId = clientId ? clientId : "";
  _clientSecret = clientSecret ? clientSecret : "";
  _wifiSsid = wifiSsid ? wifiSsid : "";
  _wifiPassword = wifiPassword ? wifiPassword : "";
  if (serverUrl && strlen(serverUrl) > 0) {
    _serverUrl = serverUrl;
    deriveCommandsUrl();
  }

  _credentialsReady = (_clientId.length() > 0 && _clientSecret.length() > 0 &&
                       (_customClient != nullptr || _wifiSsid.length() > 0));
  if (_credentialsReady) {
    configureTransport();
    if (!_customClient && _wifiSsid.length() > 0) {
      connectWiFi();
    }
  } else {
    Serial.println(F("[MbedoConnect] Warning: missing credentials."));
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
    Serial.println(F("[MbedoConnect] Failed to open NVS Preferences."));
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
    Serial.print(F("[MbedoConnect] Loaded NVS credentials for device: "));
    Serial.println(_clientId);
    configureTransport();
    connectWiFi();
  } else {
    Serial.println(F("[MbedoConnect] No NVS credentials stored yet. Use WebSerial 'Provision to ESP32 NVS' or send MBEDO_PROVISION:{...}"));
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
  Serial.println(F("[MbedoConnect] Cleared stored NVS credentials."));
}
#endif

void MbedoConnect::connectWiFi() {
  const MbedoWifiOps* wifiOps = mbedoGetWifiOps();
  if (!wifiOps || _wifiSsid.length() == 0 || _customClient != nullptr) return;

  wifiOps->begin(_wifiSsid.c_str(), _wifiPassword.c_str());

  Serial.print(F("[MbedoConnect] Connecting WiFi"));
  unsigned long start = millis();
  while (!wifiOps->isConnected() && millis() - start < 20000) {
    delay(250);
    yield();
    Serial.print(F("."));
  }
  _lastWiFiRetryMs = millis();

  if (wifiOps->isConnected()) {
    Serial.print(F("\n[MbedoConnect] Online ("));
    if (wifiOps->printLocalIp) wifiOps->printLocalIp();
    Serial.print(F(") -> "));
    Serial.println(_clientId);
    if (wifiOps->needsNtpSync && wifiOps->needsNtpSync()) {
      Serial.print(F("[MbedoConnect] Syncing NTP clock"));
      if (wifiOps->kickNtp) wifiOps->kickNtp();
      unsigned long ntpWait = millis();
      while (wifiOps->needsNtpSync() && millis() - ntpWait < 8000) {
        delay(150);
        yield();
      }
      if (!wifiOps->needsNtpSync()) {
        Serial.println(F(" OK"));
      } else {
        Serial.println(F(" pending (will finish in background)"));
      }
    }
  } else {
    Serial.print(F("\n[MbedoConnect] WiFi pending (status="));
    Serial.print(wifiOps->statusCode ? wifiOps->statusCode() : -1);
    Serial.println(F("); will retry cleanly in run()."));
  }
}

void MbedoConnect::processSerialProvisioning() {
#if defined(ESP32)
  // Do not consume Serial bytes when Serial itself is the active telemetry/command transport.
  if (_transport && (strcmp(_transport->name(), "serial") == 0 || _transport->managesOwnLink())) {
    return;
  }

  while (Serial.available() > 0) {
    int ch = Serial.read();
    if (ch < 0) break;
    if (ch == '\r') continue;
    if (ch != '\n') {
      if (_serialProvBuf.length() < 384) {
        _serialProvBuf += static_cast<char>(ch);
      }
      continue;
    }

    String line = _serialProvBuf;
    _serialProvBuf = "";
    line.trim();
    if (line.length() == 0) continue;

    if (line == F("MBEDO_CLEAR_PREFS")) {
      clearCredentials();
      continue;
    }

    if (line.startsWith(F("MBEDO_PROVISION:"))) {
      String jsonPart = line.substring(strlen("MBEDO_PROVISION:"));
#if ARDUINOJSON_VERSION_MAJOR >= 7
      JsonDocument doc;
#else
      StaticJsonDocument<512> doc;
#endif
      DeserializationError err = deserializeJson(doc, jsonPart);
      if (err) {
        Serial.print(F("[MbedoConnect] Invalid provision JSON: "));
        Serial.println(err.c_str());
        continue;
      }

      const char* id = doc["id"] | doc["clientId"] | "";
      const char* secret = doc["secret"] | doc["clientSecret"] | "";
      const char* ssid = doc["ssid"] | "";
      const char* pass = doc["pass"] | doc["password"] | "";
      const char* url = doc["serverUrl"] | "";

      if (strlen(id) == 0 || strlen(secret) == 0 || strlen(ssid) == 0) {
        Serial.println(F("[MbedoConnect] Provision payload must include id, secret, and ssid."));
        continue;
      }

      if (saveCredentials(id, secret, ssid, pass, strlen(url) > 0 ? url : nullptr)) {
        Serial.println(F("[MbedoConnect] Saved credentials to NVS flash. Connecting..."));
        beginFromPreferences(_nvsNamespace.c_str());
      }
    }
  }
#endif
}

void MbedoConnect::run() {
  processSerialProvisioning();

  unsigned long now = millis();
  const MbedoWifiOps* wifiOps = mbedoGetWifiOps();
  if (wifiOps && _credentialsReady && !_customClient && _wifiSsid.length() > 0 &&
      !wifiOps->isConnected() && now - _lastWiFiRetryMs >= _wifiRetryIntervalMs) {
    _lastWiFiRetryMs = now;
    Serial.println(F("[MbedoConnect] Reconnecting WiFi..."));
    if (wifiOps->reconnect) {
      wifiOps->reconnect(_wifiSsid.c_str(), _wifiPassword.c_str());
    }
  }

  if (_credentialsReady && isConnected() && _transport) {
    if (wifiOps && !_customClient && wifiOps->needsNtpSync && wifiOps->needsNtpSync()) {
      static unsigned long lastNtpKickMs = 0;
      if (lastNtpKickMs == 0 || now - lastNtpKickMs >= 15000UL) {
        lastNtpKickMs = now;
        if (wifiOps->kickNtp) wifiOps->kickNtp();
      }
    }
    _transport->loop();
    while (_transport->hasPendingPush()) {
      if (!pollCommands()) break;
    }
    flushOfflineBuffer();
  }

  for (uint8_t i = 0; i < _adapterCount; i++) {
    if (_adapters[i]) {
      _adapters[i]->loop(*this);
    }
  }

  if (_pollIntervalMs > 0 && _credentialsReady && isConnected() && now - _lastPollMs >= _pollIntervalMs) {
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

bool MbedoConnect::dispatchKey(const char* key, JsonVariantConst value) {
  if (!key || strlen(key) == 0) return false;
  bool matched = false;

  for (uint8_t i = 0; i < _handlerCount; i++) {
    if (_handlers[i].key == key && _handlers[i].callback) {
      _handlers[i].callback(value);
      matched = true;
    }
  }

  for (uint8_t i = 0; i < _adapterCount; i++) {
    if (_adapters[i] && _adapters[i]->handleCommand(key, value)) {
      matched = true;
    }
  }
  return matched;
}

void MbedoConnect::dispatchCommandObject(JsonObjectConst cmdObj) {
  const char* reqId = cmdObj["requestId"] | (const char*)nullptr;
  _lastRequestId = reqId ? reqId : "";
  bool matched = false;

  if (_anyCallback) {
    _anyCallback(cmdObj);
    matched = true;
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

    if (dispatchKey(cmdName, wrapperVal)) matched = true;
  }

  // 2. Dispatch direct RAW_JSON keys (e.g. {"fan1": "ON", "fan1_speed": 3})
  for (JsonPairConst kv : cmdObj) {
    const char* key = kv.key().c_str();
    if (strcmp(key, "command") == 0 || strcmp(key, "params") == 0 ||
        strcmp(key, "requestId") == 0 || strcmp(key, "timestamp") == 0) {
      continue;
    }
    if (cmdName && strcmp(key, cmdName) == 0) continue;

    if (dispatchKey(key, kv.value())) matched = true;
  }

  // 3. Dispatch inner COMMAND_WRAPPER params keys (e.g. {"command":"set_fan","params":{"fan1":"ON"}})
  if (cmdObj["params"].is<JsonObjectConst>()) {
    JsonObjectConst params = cmdObj["params"].as<JsonObjectConst>();
    for (JsonPairConst kv : params) {
      const char* key = kv.key().c_str();
      if (cmdName && strcmp(key, cmdName) == 0) continue;

      if (dispatchKey(key, kv.value())) matched = true;
    }
  }

  if (_autoAck && matched && _lastRequestId.length() > 0) {
    sendAck(_lastRequestId.c_str(), true);
  }
}

void MbedoConnect::parseAndDispatchResponse(const String& responseBody) {
  if (responseBody.length() == 0) return;

#if ARDUINOJSON_VERSION_MAJOR >= 7
  JsonDocument respDoc;
#else
  StaticJsonDocument<MBEDO_JSON_DOC_SIZE> respDoc;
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

void MbedoConnect::enqueueOffline(const String& payload) {
  if (!_offlineBufferEnabled || !_offlineQueue || payload.length() == 0) return;
  if (_offlineCount >= MBEDO_OFFLINE_QUEUE_SIZE) {
    _offlineHead = (_offlineHead + 1) % MBEDO_OFFLINE_QUEUE_SIZE;
    _offlineCount--;
  }
  _offlineQueue[_offlineTail] = payload;
  _offlineTail = (_offlineTail + 1) % MBEDO_OFFLINE_QUEUE_SIZE;
  _offlineCount++;
}

void MbedoConnect::flushOfflineBuffer() {
  if (!_offlineBufferEnabled || !_offlineQueue || _offlineCount == 0) return;
  if (!_credentialsReady || !isConnected() || !_transport || !_transport->isReady()) {
    return;
  }

  unsigned long now = millis();
  if (now - _lastOfflineFlushMs < _offlineFlushIntervalMs) return;
  _lastOfflineFlushMs = now;

  int code = 0;
  String response;
  bool ok = _transport->sendTelemetry(_offlineQueue[_offlineHead], code, response);
  _lastStatusCode = code;
  if (!ok) {
    return;
  }
  if (code >= 200 && code < 300) {
    parseAndDispatchResponse(response);
    _offlineQueue[_offlineHead] = "";
    _offlineHead = (_offlineHead + 1) % MBEDO_OFFLINE_QUEUE_SIZE;
    _offlineCount--;
  }
}

bool MbedoConnect::send() {
  if (!_credentialsReady) {
    return false;
  }

  for (uint8_t i = 0; i < _adapterCount; i++) {
    if (_adapters[i]) {
      _adapters[i]->collectTelemetry(*this);
    }
  }

  bool online = (isConnected() && _transport && _transport->isReady());
  const MbedoWifiOps* wifiOps = mbedoGetWifiOps();
  bool wifiActive = (online && wifiOps && !_customClient &&
                     !(_transport && (_transport->managesOwnLink() || strcmp(_transport->name(), "serial") == 0)) &&
                     wifiOps->isConnected && wifiOps->isConnected());
  _telemetryDoc["rssi"] = (wifiActive && wifiOps->rssi) ? wifiOps->rssi() : 0;
  _telemetryDoc["uptime"] = millis() / 1000;

  if (online) {
    String body;
    body.reserve(static_cast<unsigned int>(measureJson(_telemetryDoc) + 1));
    serializeJson(_telemetryDoc, body);

    int code = 0;
    String response;
    bool sent = _transport->sendTelemetry(body, code, response);
    _lastStatusCode = code;
    if (sent) {
      if (code >= 200 && code < 300) {
        parseAndDispatchResponse(response);
        clearPayload();
        return true;
      }
      Serial.print(F("[MbedoConnect] Upload failed (HTTP "));
      Serial.print(code);
      Serial.print(F("): "));
      Serial.println(response);
    } else {
      Serial.print(F("[MbedoConnect] Upload failed (transport="));
      Serial.print(_transport->name());
      Serial.println(F(")"));
    }
  }

  if (_offlineBufferEnabled) {
    _telemetryDoc["queued"] = true;
    String queuedBody;
    queuedBody.reserve(static_cast<unsigned int>(measureJson(_telemetryDoc) + 1));
    serializeJson(_telemetryDoc, queuedBody);
    enqueueOffline(queuedBody);
    clearPayload();
  }
  return false;
}

bool MbedoConnect::pollCommands() {
  if (!_credentialsReady || !isConnected() || !_transport || !_transport->isReady()) {
    return false;
  }

  int code = 0;
  String response;
  bool polled = _transport->pollCommands(code, response);
  _lastStatusCode = code;
  if (!polled) {
    return false;
  }

  if (code >= 200 && code < 300) {
    parseAndDispatchResponse(response);
    return true;
  }
  return false;
}

MbedoConnect Mbedo;
