#define MBEDO_COMPILING_CORE_CPP 1
#include "MbedoConfig.h"
#include "MbedoHttpTransport.h"

#if !defined(MBEDO_FORCE_NO_WIFI_CPP)
  #if defined(ESP32)
    #define MBEDO_CPP_NATIVE_HTTP 1
    #define MBEDO_CPP_BEARSSL 0
    #include <WiFi.h>
    #include <WiFiClientSecure.h>
    #include <HTTPClient.h>
  #elif defined(ESP8266)
    #define MBEDO_CPP_NATIVE_HTTP 1
    #define MBEDO_CPP_BEARSSL 1
    #include <ESP8266WiFi.h>
    #include <WiFiClientSecure.h>
    #include <ESP8266HTTPClient.h>
  #elif defined(ARDUINO_RASPBERRY_PI_PICO_W) || defined(ARDUINO_RASPBERRY_PI_PICO_2W) || defined(PICO_CYW43_SUPPORTED)
    #define MBEDO_CPP_NATIVE_HTTP 1
    #define MBEDO_CPP_BEARSSL 1
    #include <WiFi.h>
    #include <WiFiClientSecure.h>
    #include <HTTPClient.h>
  #endif
#endif

#ifndef MBEDO_CPP_NATIVE_HTTP
  #define MBEDO_CPP_NATIVE_HTTP 0
#endif
#ifndef MBEDO_CPP_BEARSSL
  #define MBEDO_CPP_BEARSSL 0
#endif

struct MbedoHttpTransport::NativeState {
#if MBEDO_CPP_NATIVE_HTTP
  #if MBEDO_CPP_BEARSSL
  BearSSL::WiFiClientSecure tlsClient;
  BearSSL::X509List* cert = nullptr;
  BearSSL::Session tlsSession;
  #else
  WiFiClientSecure tlsClient;
  #endif
  WiFiClient plainClient;
  HTTPClient http;
  bool tlsInitialized = false;

  ~NativeState() {
    http.setReuse(false);
    http.end();
    tlsClient.stop();
    plainClient.stop();
  #if MBEDO_CPP_BEARSSL
    delete cert;
    cert = nullptr;
  #endif
  }
#else
  uint8_t dummy = 0;
#endif
};

MbedoHttpTransport::MbedoHttpTransport()
  : _rootCa(nullptr),
    _timeoutMs(5000),
    _keepAlive(true),
    _configured(false),
    _customClient(nullptr),
    _customClientIsTls(false),
    _linkReady(nullptr),
    _native(nullptr),
    _tlsRxBytes(0),
    _tlsTxBytes(0) {}

MbedoHttpTransport::~MbedoHttpTransport() {
  resetConnections();
  delete _native;
  _native = nullptr;
}

bool MbedoHttpTransport::ensureNativeState() {
#if MBEDO_CPP_NATIVE_HTTP
  if (!_native) {
    _native = new NativeState();
    if (!_native) return false;
  #if MBEDO_CPP_BEARSSL
    if (_tlsRxBytes >= 512 && _tlsTxBytes >= 512) {
      _native->tlsClient.setBufferSizes(_tlsRxBytes, _tlsTxBytes);
    }
  #endif
  }
  return true;
#else
  return false;
#endif
}

void MbedoHttpTransport::setTlsBufferSizes(uint16_t rxBytes, uint16_t txBytes) {
  _tlsRxBytes = rxBytes;
  _tlsTxBytes = txBytes;
#if MBEDO_CPP_NATIVE_HTTP && MBEDO_CPP_BEARSSL
  if (_native && rxBytes >= 512 && txBytes >= 512) {
    _native->tlsClient.setBufferSizes(rxBytes, txBytes);
  }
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
  _customClient = config.customClient;
  _customClientIsTls = config.customClientIsTls;
  _linkReady = config.linkReady;
  _configured = (_clientId.length() > 0 && _clientSecret.length() > 0 && _serverUrl.length() > 0);

#if MBEDO_CPP_NATIVE_HTTP
  if (_native) {
    if (rootCaChanged) {
      _native->tlsInitialized = false;
  #if MBEDO_CPP_BEARSSL
      delete _native->cert;
      _native->cert = nullptr;
  #endif
    }
    if (rootCaChanged || urlChanged || !_keepAlive) {
      resetConnections();
    }
  }
#else
  (void)rootCaChanged;
  (void)urlChanged;
#endif

  return _configured;
}

void MbedoHttpTransport::end() {
  if (_customClient) {
    _customClient->stop();
  }
  resetConnections();
}

bool MbedoHttpTransport::isReady() const {
  if (!_configured) return false;
  if (_linkReady) return _linkReady();
  if (_customClient) return true;
  return mbedoCheckDefaultLinkReady();
}

void MbedoHttpTransport::resetConnections() {
#if MBEDO_CPP_NATIVE_HTTP
  if (_native) {
    _native->http.setReuse(false);
    _native->http.end();
    _native->tlsClient.stop();
    _native->plainClient.stop();
  }
#endif
}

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

bool MbedoHttpTransport::performViaClient(
  Client* transport,
  const String& host,
  uint16_t port,
  const String& hostPort,
  const String& path,
  const char* method,
  const String& requestBody,
  int& outStatusCode,
  String& outResponseBody
) {
  if (!transport) return false;
  if (transport->connected()) {
    transport->stop();
  }
  transport->setTimeout(_timeoutMs);

  if (!transport->connect(host.c_str(), port)) {
    Serial.println(F("[MbedoHttp] Failed to open connection."));
    return false;
  }

  transport->print(method);
  transport->print(F(" "));
  transport->print(path);
  transport->println(F(" HTTP/1.0"));
  transport->print(F("Host: "));
  transport->println(hostPort);
  transport->print(F("x-client-id: "));
  transport->println(_clientId);
  transport->print(F("x-client-secret: "));
  transport->println(_clientSecret);
  transport->println(F("Connection: close"));
  if (requestBody.length() > 0) {
    transport->println(F("Content-Type: application/json"));
    transport->print(F("Content-Length: "));
    transport->println(requestBody.length());
  }
  transport->println();
  if (requestBody.length() > 0) {
    transport->print(requestBody);
  }

  unsigned long start = millis();
  while (transport->connected() && !transport->available() && millis() - start < _timeoutMs) {
    delay(5);
  }

  String statusLine = transport->readStringUntil('\n');
  statusLine.trim();
  int sp1 = statusLine.indexOf(' ');
  if (sp1 >= 0) {
    outStatusCode = statusLine.substring(sp1 + 1).toInt();
  }

  int contentLength = -1;
  while ((transport->connected() || transport->available()) && millis() - start < _timeoutMs) {
    String headerLine = transport->readStringUntil('\n');
    headerLine.trim();
    if (headerLine.length() == 0) break;
    if (headerLine.length() > 15) {
      String prefix = headerLine.substring(0, 15);
      prefix.toLowerCase();
      if (prefix == F("content-length:")) {
        contentLength = headerLine.substring(15).toInt();
      }
    }
  }

  if (contentLength == 0) {
    transport->stop();
    return outStatusCode > 0;
  }

  size_t maxResp = MBEDO_MAX_HTTP_RESPONSE;
  if (contentLength > 0) {
    size_t reserveLen = static_cast<size_t>(contentLength);
    if (reserveLen > maxResp) reserveLen = maxResp;
    outResponseBody.reserve(static_cast<unsigned int>(reserveLen));
  } else {
    outResponseBody.reserve(128);
  }

  uint8_t rxBuf[129];
  while (transport->connected() || transport->available()) {
    if (contentLength > 0 && outResponseBody.length() >= static_cast<unsigned int>(contentLength)) {
      break;
    }
    int avail = transport->available();
    if (avail > 0) {
      size_t toRead = static_cast<size_t>(avail);
      if (toRead > sizeof(rxBuf) - 1) toRead = sizeof(rxBuf) - 1;
      if (contentLength > 0) {
        size_t rem = static_cast<size_t>(contentLength) - outResponseBody.length();
        if (toRead > rem) toRead = rem;
      }
      int n = transport->read(rxBuf, toRead);
      if (n > 0) {
        if (outResponseBody.length() < maxResp) {
          size_t room = maxResp - outResponseBody.length();
          size_t copyLen = static_cast<size_t>(n);
          if (copyLen > room) copyLen = room;
          rxBuf[copyLen] = '\0';
          outResponseBody += reinterpret_cast<const char*>(rxBuf);
        }
        continue;
      }
    }
    if (millis() - start >= _timeoutMs) break;
    delay(2);
  }
  transport->stop();
  return outStatusCode > 0;
}

namespace {
struct MbedoHttpClientCtx {
  MbedoHttpTransport* self;
  const String* host;
  uint16_t port;
  const String* hostPort;
  const String* path;
  const char* method;
  const String* requestBody;
  int* outStatusCode;
  String* outResponseBody;
  bool (MbedoHttpTransport::*fn)(
    Client*, const String&, uint16_t, const String&, const String&,
    const char*, const String&, int&, String&
  );
};

static bool mbedoExecViaWifiClient(Client* client, void* rawCtx) {
  MbedoHttpClientCtx* ctx = static_cast<MbedoHttpClientCtx*>(rawCtx);
  return (ctx->self->*(ctx->fn))(
    client, *ctx->host, ctx->port, *ctx->hostPort, *ctx->path,
    ctx->method, *ctx->requestBody, *ctx->outStatusCode, *ctx->outResponseBody
  );
}
}  // namespace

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
  const MbedoWifiOps* wifiOps = mbedoGetWifiOps();

  if (_customClient || !MBEDO_CPP_NATIVE_HTTP || !wifiOps) {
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

    if (_customClient) {
      if (useHttps && !_customClientIsTls) {
        Serial.println(F("[MbedoHttp] Custom Client is plain TCP; configure http:// or pass isTls=true."));
        return false;
      }
      return performViaClient(_customClient, host, port, hostPort, path, method, requestBody, outStatusCode, outResponseBody);
    }

    if (wifiOps && wifiOps->withHttpClient) {
      MbedoHttpClientCtx ctx{
        this, &host, port, &hostPort, &path, method, &requestBody,
        &outStatusCode, &outResponseBody, &MbedoHttpTransport::performViaClient
      };
      return wifiOps->withHttpClient(useHttps, mbedoExecViaWifiClient, &ctx);
    }

    Serial.println(F("[MbedoHttp] Non-WiFi board requires Mbedo.setClient(&ethClient) or MbedoSerialTransport."));
    return false;
  }

#if MBEDO_CPP_NATIVE_HTTP
  if (!ensureNativeState()) return false;
  uint8_t maxAttempts = _keepAlive ? 2 : 1;

  for (uint8_t attempt = 0; attempt < maxAttempts; attempt++) {
    _native->http.setTimeout(_timeoutMs);
    _native->http.setReuse(_keepAlive);

    bool begun = false;
    if (useHttps) {
      if (!_native->tlsInitialized) {
  #if MBEDO_CPP_BEARSSL
        if (_rootCa) {
          _native->cert = new BearSSL::X509List(_rootCa);
          _native->tlsClient.setTrustAnchors(_native->cert);
        } else {
          _native->tlsClient.setInsecure();
        }
        _native->tlsClient.setSession(&_native->tlsSession);
  #else
        if (_rootCa) {
          _native->tlsClient.setCACert(_rootCa);
        } else {
          _native->tlsClient.setInsecure();
        }
  #endif
        _native->tlsInitialized = true;
      }
      begun = _native->http.begin(_native->tlsClient, url);
    } else {
      begun = _native->http.begin(_native->plainClient, url);
    }

    if (!begun) {
      Serial.println(F("[MbedoHttp] Failed to open connection."));
      return false;
    }

    _native->http.addHeader(F("x-client-id"), _clientId);
    _native->http.addHeader(F("x-client-secret"), _clientSecret);
    if (requestBody.length() > 0) {
      _native->http.addHeader(F("Content-Type"), F("application/json"));
    }

    outStatusCode = strcmp(method, "POST") == 0 ? _native->http.POST(requestBody) : _native->http.GET();
    if (outStatusCode > 0) {
      int sz = _native->http.getSize();
      if (sz > 0 && sz <= MBEDO_MAX_HTTP_RESPONSE) {
        outResponseBody.reserve(static_cast<unsigned int>(sz));
      }
      outResponseBody = _native->http.getString();
      _native->http.end();
      return true;
    }

    if (attempt + 1 == maxAttempts) {
      Serial.print(F("[MbedoHttp] Request failed ("));
      Serial.print(HTTPClient::errorToString(outStatusCode));
      Serial.println(')');
  #if MBEDO_CPP_BEARSSL
      if (useHttps) {
        char sslErr[96] = {0};
        _native->tlsClient.getLastSSLError(sslErr, sizeof(sslErr));
        if (sslErr[0] != '\0') {
          Serial.print(F("[MbedoHttp] BearSSL: "));
          Serial.println(sslErr);
        }
      }
  #endif
    }
    resetConnections();
  }
#endif

  return false;
}
