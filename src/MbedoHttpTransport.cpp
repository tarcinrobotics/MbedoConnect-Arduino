#include "MbedoHttpTransport.h"

MbedoHttpTransport::MbedoHttpTransport()
  : _rootCa(nullptr),
    _timeoutMs(5000),
    _keepAlive(true),
    _configured(false)
#if !(defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS))
  #if defined(ESP8266)
    , _cert(nullptr)
  #endif
    , _tlsInitialized(false)
#endif
{}

MbedoHttpTransport::~MbedoHttpTransport() {
#if !(defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS))
  resetConnections();
  #if defined(ESP8266)
  delete _cert;
  _cert = nullptr;
  #endif
#endif
}

bool MbedoHttpTransport::begin(const MbedoTransportConfig& config) {
  bool rootCaChanged = (_rootCa != config.rootCa);
  bool urlChanged = (_serverUrl != (config.serverUrl ? config.serverUrl : ""));

  _clientId = config.clientId ? config.clientId : "";
  _clientSecret = config.clientSecret ? config.clientSecret : "";
  _serverUrl = config.serverUrl ? config.serverUrl : "";
  _commandsUrl = config.commandsUrl ? config.commandsUrl : "";
  _rootCa = config.rootCa;
  _timeoutMs = config.timeoutMs >= 500 ? config.timeoutMs : 500;
  _keepAlive = config.keepAlive;
  _configured = (_clientId.length() > 0 && _clientSecret.length() > 0 && _serverUrl.length() > 0);

#if !(defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS))
  if (rootCaChanged) {
    _tlsInitialized = false;
  #if defined(ESP8266)
    delete _cert;
    _cert = nullptr;
  #endif
  }
  if (rootCaChanged || urlChanged || !_keepAlive) {
    resetConnections();
  }
#else
  (void)rootCaChanged;
  (void)urlChanged;
#endif

  return _configured;
}

void MbedoHttpTransport::end() {
#if !(defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS))
  resetConnections();
#endif
}

bool MbedoHttpTransport::isReady() const {
  return _configured && WiFi.status() == WL_CONNECTED;
}

#if !(defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS))
void MbedoHttpTransport::resetConnections() {
  _http.setReuse(false);
  _http.end();
  _tlsClient.stop();
  _plainClient.stop();
}
#endif

bool MbedoHttpTransport::sendTelemetry(
  const String& payload,
  int& outStatusCode,
  String& outResponseBody
) {
  return performHttpRequest(_serverUrl, "POST", payload, outStatusCode, outResponseBody);
}

bool MbedoHttpTransport::pollCommands(
  int& outStatusCode,
  String& outResponseBody
) {
  return performHttpRequest(_commandsUrl, "GET", "", outStatusCode, outResponseBody);
}

bool MbedoHttpTransport::sendAck(
  const String& ackUrl,
  const String& payload,
  int& outStatusCode,
  String& outResponseBody
) {
  return performHttpRequest(ackUrl, "POST", payload, outStatusCode, outResponseBody);
}

bool MbedoHttpTransport::performHttpRequest(
  const String& url,
  const char* method,
  const String& requestBody,
  int& outStatusCode,
  String& outResponseBody
) {
  outStatusCode = 0;
  outResponseBody = "";
  if (!_configured || url.length() == 0) return false;

  bool useHttps = url.startsWith("https://");

#if defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS)
  // Minimal HTTP/1.0 transport for Arduino UNO R4 WiFi (WiFiS3) avoiding chunked-encoding framing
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
  transport->setTimeout(_timeoutMs);

  if (!transport->connect(host.c_str(), port)) {
    Serial.println("[MbedoConnect] Failed to open connection.");
    return false;
  }

  transport->print(method);
  transport->print(" ");
  transport->print(path);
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
  while (transport->connected() && !transport->available() && millis() - start < _timeoutMs) {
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
    if (millis() - start >= _timeoutMs) break;
    delay(2);
  }
  transport->stop();
  return outStatusCode > 0;
#else
  uint8_t maxAttempts = _keepAlive ? 2 : 1;

  for (uint8_t attempt = 0; attempt < maxAttempts; attempt++) {
    _http.setTimeout(_timeoutMs);
    _http.setReuse(_keepAlive);

    bool begun = false;
    if (useHttps) {
      if (!_tlsInitialized && _rootCa) {
#if defined(ESP8266)
        _cert = new BearSSL::X509List(_rootCa);
        _tlsClient.setTrustAnchors(_cert);
#else
        _tlsClient.setCACert(_rootCa);
#endif
        _tlsInitialized = true;
      }
      begun = _http.begin(_tlsClient, url);
    } else {
      begun = _http.begin(_plainClient, url);
    }

    if (!begun) {
      Serial.println("[MbedoConnect] Failed to open connection.");
      return false;
    }

    _http.addHeader("x-client-id", _clientId);
    _http.addHeader("x-client-secret", _clientSecret);
    if (requestBody.length() > 0) {
      _http.addHeader("Content-Type", "application/json");
    }

    outStatusCode = strcmp(method, "POST") == 0 ? _http.POST(requestBody) : _http.GET();
    if (outStatusCode > 0) {
      outResponseBody = _http.getString();
      _http.end();
      return true;
    }

    // Stale keep-alive socket closed by peer: tear down and retry once on a fresh connection.
    resetConnections();
  }

  return false;
#endif
}
