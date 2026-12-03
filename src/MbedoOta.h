#pragma once

#include <Arduino.h>
#include "MbedoConnect.h"
#include "MbedoAdapter.h"

#if defined(ESP32) || defined(ESP8266)

#include "MbedoCerts.h"

#if defined(ESP32)
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
  #include <HTTPClient.h>
  #include <Update.h>
#else
  #include <ESP8266WiFi.h>
  #include <WiFiClientSecure.h>
  #include <ESP8266HTTPClient.h>
  #include <Updater.h>
#endif

typedef void (*MbedoOtaProgressCallback)(size_t written, size_t total);

/**
 * Header-only zero-dependency HTTPS OTA firmware updater for ESP32 & ESP8266.
 * Plugs into MbedoConnect via Mbedo.addAdapter(&ota) to handle "ota_update" commands,
 * or runs directly via ota.updateFromUrl(...).
 */
class MbedoOta : public IMbedoProtocolAdapter {
public:
  inline MbedoOta();

  const char* name() const override { return "ota"; }
  inline bool begin(MbedoConnect& client) override;
  inline void loop(MbedoConnect& client) override;
  inline bool handleCommand(const char* key, JsonVariantConst value) override;

  inline bool updateFromUrl(
    const char* url,
    const char* expectedMd5 = nullptr,
    bool rebootOnSuccess = true
  );

  inline void setCommandKey(const char* commandKey);
  inline void setSendAuthHeaders(bool enabled);
  inline void setAllowInsecure(bool allowInsecure);
  inline void setRebootOnSuccess(bool reboot);
  inline void setTimeout(uint16_t timeoutMs);
  inline void onProgress(MbedoOtaProgressCallback callback);
  const String& getLastError() const { return _lastError; }

private:
  MbedoConnect* _client;
  String _commandKey;
  String _lastError;
  bool _sendAuthHeaders;
  bool _allowInsecure;
  bool _rebootOnSuccess;
  uint16_t _timeoutMs;
  MbedoOtaProgressCallback _progressCallback;
};

inline MbedoOta::MbedoOta()
  : _client(nullptr),
    _commandKey("ota_update"),
    _sendAuthHeaders(true),
    _allowInsecure(false),
    _rebootOnSuccess(true),
    _timeoutMs(15000),
    _progressCallback(nullptr) {}

inline bool MbedoOta::begin(MbedoConnect& client) {
  _client = &client;
  return true;
}

inline void MbedoOta::loop(MbedoConnect& client) {
  (void)client;
}

inline void MbedoOta::setCommandKey(const char* commandKey) {
  if (commandKey && strlen(commandKey) > 0) {
    _commandKey = commandKey;
  }
}

inline void MbedoOta::setSendAuthHeaders(bool enabled) {
  _sendAuthHeaders = enabled;
}

inline void MbedoOta::setAllowInsecure(bool allowInsecure) {
  _allowInsecure = allowInsecure;
}

inline void MbedoOta::setRebootOnSuccess(bool reboot) {
  _rebootOnSuccess = reboot;
}

inline void MbedoOta::setTimeout(uint16_t timeoutMs) {
  _timeoutMs = timeoutMs >= 3000 ? timeoutMs : 3000;
}

inline void MbedoOta::onProgress(MbedoOtaProgressCallback callback) {
  _progressCallback = callback;
}

inline bool MbedoOta::handleCommand(const char* key, JsonVariantConst value) {
  if (!key || _commandKey != key) return false;

  const char* url = nullptr;
  const char* md5 = nullptr;
  bool reboot = _rebootOnSuccess;

  if (value.is<JsonObjectConst>()) {
    JsonObjectConst obj = value.as<JsonObjectConst>();
    url = obj["url"] | obj["firmwareUrl"] | (const char*)nullptr;
    md5 = obj["md5"] | (const char*)nullptr;
    if (!obj["reboot"].isNull()) {
      reboot = MbedoConnect::isOn(obj["reboot"]);
    }
  } else if (value.is<const char*>()) {
    url = value.as<const char*>();
  }

  if (!url || strlen(url) == 0) {
    _lastError = "Missing OTA firmware URL";
    if (_client && _client->getLastRequestId().length() > 0) {
      _client->sendAck(_client->getLastRequestId().c_str(), false, _lastError.c_str());
    }
    return true;
  }

  bool ok = updateFromUrl(url, md5, reboot);
  if (!ok && _client && _client->getLastRequestId().length() > 0) {
    _client->sendAck(_client->getLastRequestId().c_str(), false, _lastError.c_str());
  }
  return true;
}

inline bool MbedoOta::updateFromUrl(
  const char* url,
  const char* expectedMd5,
  bool rebootOnSuccess
) {
  _lastError = "";
  if (!url || strlen(url) == 0) {
    _lastError = "Empty OTA URL";
    return false;
  }
  if (WiFi.status() != WL_CONNECTED) {
    _lastError = "WiFi not connected";
    return false;
  }

  String targetUrl(url);
  bool useHttps = targetUrl.startsWith("https://");

#if defined(ESP8266)
  BearSSL::WiFiClientSecure tlsClient;
  BearSSL::X509List cert(MBEDO_ROOT_CA_PEM);
  if (useHttps) {
    if (_allowInsecure) {
      tlsClient.setInsecure();
    } else {
      tlsClient.setTrustAnchors(&cert);
    }
  }
#else
  WiFiClientSecure tlsClient;
  if (useHttps) {
    if (_allowInsecure) {
      tlsClient.setInsecure();
    } else {
      tlsClient.setCACert(MBEDO_ROOT_CA_PEM);
    }
  }
#endif

  WiFiClient plainClient;
  HTTPClient http;
  http.setTimeout(_timeoutMs);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

  bool begun = useHttps ? http.begin(tlsClient, targetUrl) : http.begin(plainClient, targetUrl);
  if (!begun) {
    _lastError = "HTTPClient begin failed";
    return false;
  }

  if (_sendAuthHeaders && _client && _client->_clientId.length() > 0 && _client->_clientSecret.length() > 0) {
    http.addHeader("x-client-id", _client->_clientId);
    http.addHeader("x-client-secret", _client->_clientSecret);
  }

  int code = http.GET();
  if (code != HTTP_CODE_OK) {
    _lastError = "HTTP GET failed (" + String(code) + ")";
    http.end();
    return false;
  }

  int contentLength = http.getSize();
#if defined(ESP8266)
  if (contentLength <= 0) {
    _lastError = "Missing Content-Length header";
    http.end();
    return false;
  }
  if (!Update.begin(static_cast<size_t>(contentLength), U_FLASH)) {
    _lastError = "Update.begin failed: " + Update.getErrorString();
    http.end();
    return false;
  }
#else
  size_t targetSize = contentLength > 0 ? static_cast<size_t>(contentLength) : UPDATE_SIZE_UNKNOWN;
  if (!Update.begin(targetSize, U_FLASH)) {
    _lastError = "Update.begin failed (" + String(Update.getError()) + ")";
    http.end();
    return false;
  }
#endif

  if (expectedMd5 && strlen(expectedMd5) == 32) {
    Update.setMD5(expectedMd5);
  }

  if (_progressCallback) {
    Update.onProgress(_progressCallback);
  }

  WiFiClient* stream = http.getStreamPtr();
  if (!stream) {
    _lastError = "Null HTTP stream";
#if defined(ESP32)
    Update.abort();
#endif
    http.end();
    return false;
  }

  size_t totalWritten = 0;
  uint8_t buf[1024];
  unsigned long lastDataMs = millis();

  while (http.connected() && (contentLength < 0 || totalWritten < static_cast<size_t>(contentLength))) {
    int avail = stream->available();
    if (avail > 0) {
      size_t toRead = static_cast<size_t>(avail);
      if (toRead > sizeof(buf)) toRead = sizeof(buf);
      int readLen = stream->readBytes(buf, toRead);
      if (readLen > 0) {
        size_t w = Update.write(buf, static_cast<size_t>(readLen));
        if (w != static_cast<size_t>(readLen)) {
          _lastError = "Flash write mismatch";
#if defined(ESP32)
          Update.abort();
#endif
          http.end();
          return false;
        }
        totalWritten += w;
        lastDataMs = millis();
        if (_progressCallback) {
          _progressCallback(totalWritten, contentLength > 0 ? static_cast<size_t>(contentLength) : 0);
        }
      }
    } else {
      if (millis() - lastDataMs > _timeoutMs) {
        _lastError = "OTA stream timeout";
#if defined(ESP32)
        Update.abort();
#endif
        http.end();
        return false;
      }
      delay(2);
    }
  }

  http.end();

  if (!Update.end(contentLength < 0)) {
#if defined(ESP8266)
    _lastError = "Update.end failed: " + Update.getErrorString();
#else
    _lastError = "Update.end failed (" + String(Update.getError()) + ")";
#endif
    return false;
  }

  Serial.print(F("[MbedoOta] Firmware updated ("));
  Serial.print(totalWritten);
  Serial.println(F(" bytes)."));

  if (_client && _client->getLastRequestId().length() > 0) {
    _client->sendAck(_client->getLastRequestId().c_str(), true, "OTA applied");
  }

  if (rebootOnSuccess) {
    Serial.println(F("[MbedoOta] Rebooting..."));
    Serial.flush();
    delay(250);
    ESP.restart();
  }

  return true;
}

#endif
