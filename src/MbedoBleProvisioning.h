#pragma once

#include <Arduino.h>
#include "MbedoConfig.h"
#include "MbedoConnect.h"
#include "MbedoAdapter.h"

#if defined(ESP32)
  #include <WiFi.h>
  #include <esp_arduino_version.h>
  #if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 4
    #include <BLE.h>
    #define MBEDO_HAS_BLE_PROV 1
    #define MBEDO_BLE_BACKEND_ESP32_V4 1
  #else
    #include <BLEDevice.h>
    #include <BLEServer.h>
    #include <BLEUtils.h>
    #include <BLE2902.h>
    #define MBEDO_HAS_BLE_PROV 1
    #define MBEDO_BLE_BACKEND_ESP32_LEGACY 1
  #endif
#elif defined(__has_include)
  #if __has_include(<ArduinoBLE.h>)
    #include <ArduinoBLE.h>
    #define MBEDO_HAS_BLE_PROV 1
    #define MBEDO_BLE_BACKEND_ARDUINOBLE 1
  #endif
#endif

#ifndef MBEDO_HAS_BLE_PROV
  #define MBEDO_HAS_BLE_PROV 0
#endif
#ifndef MBEDO_BLE_BACKEND_ESP32_V4
  #define MBEDO_BLE_BACKEND_ESP32_V4 0
#endif
#ifndef MBEDO_BLE_BACKEND_ESP32_LEGACY
  #define MBEDO_BLE_BACKEND_ESP32_LEGACY 0
#endif
#ifndef MBEDO_BLE_BACKEND_ARDUINOBLE
  #define MBEDO_BLE_BACKEND_ARDUINOBLE 0
#endif

#if MBEDO_HAS_BLE_PROV

#ifndef MBEDO_BLE_SERVICE_UUID
#define MBEDO_BLE_SERVICE_UUID "4d626564-6f00-4001-b5a3-000000000001"
#endif

#ifndef MBEDO_BLE_WRITE_CHAR_UUID
#define MBEDO_BLE_WRITE_CHAR_UUID "4d626564-6f00-4001-b5a3-000000000002"
#endif

#ifndef MBEDO_BLE_STATUS_CHAR_UUID
#define MBEDO_BLE_STATUS_CHAR_UUID "4d626564-6f00-4001-b5a3-000000000003"
#endif

typedef void (*MbedoBleSavedCallback)(
  const char* clientId,
  const char* clientSecret,
  const char* ssid,
  const char* pass,
  const char* serverUrl
);

/**
 * Header-only zero-dependency BLE GATT Wi-Fi & Device Credential Provisioning adapter.
 * Supports ESP32 Arduino 4.x (<BLE.h>), ESP32 Arduino 2.x/3.x (<BLEDevice.h>),
 * and ArduinoBLE boards (UNO R4 WiFi, Nano 33 IoT, Pico W).
 *
 * Accepts JSON payloads matching WebSerial format:
 *   {"id":"...","secret":"...","ssid":"...","pass":"...","serverUrl":"..."}
 * (with optional "MBEDO_PROVISION:" prefix) over BLE GATT write characteristic,
 * saves into ESP32 NVS Flash / calls Mbedo.begin(), and reports status via notify.
 */
class MbedoBleProvisioning : public IMbedoProtocolAdapter {
public:
  inline explicit MbedoBleProvisioning(const char* namePrefix = "MbedoConnect");
  inline ~MbedoBleProvisioning() override;

  const char* name() const override { return "ble-provisioning"; }
  inline bool begin(MbedoConnect& client) override;
  inline void loop(MbedoConnect& client) override;

  inline bool start();
  inline void stop();
  bool isActive() const { return _active; }
  const String& getDeviceName() const { return _deviceName; }
  const String& getStatus() const { return _status; }

  inline void setAutoStartWhenUnprovisioned(bool enabled);
  inline void setAutoStopOnConnect(bool enabled, unsigned long delayMs = 3000);
  inline void onCredentialsSaved(MbedoBleSavedCallback callback);

private:
  MbedoConnect* _client;
  String _namePrefix;
  String _deviceName;
  String _status;
  String _rxAccum;
  String _pendingPayload;
  volatile bool _hasPending;
  bool _active;
  bool _autoStart;
  bool _autoStopOnConnect;
  unsigned long _autoStopDelayMs;
  unsigned long _connectedSinceMs;
  MbedoBleSavedCallback _savedCallback;

#if MBEDO_BLE_BACKEND_ESP32_V4
  BLECharacteristic _writeChar;
  BLECharacteristic _statusChar;
#elif MBEDO_BLE_BACKEND_ESP32_LEGACY
  BLEServer* _server;
  BLECharacteristic* _writeChar;
  BLECharacteristic* _statusChar;

  class ServerCallbacks : public BLEServerCallbacks {
  public:
    explicit ServerCallbacks(MbedoBleProvisioning* owner) : _owner(owner) {}
    void onConnect(BLEServer* pServer) override { (void)pServer; }
    void onDisconnect(BLEServer* pServer) override {
      if (_owner && _owner->_active && pServer) {
        pServer->getAdvertising()->start();
      }
    }
  private:
    MbedoBleProvisioning* _owner;
  };

  class WriteCallbacks : public BLECharacteristicCallbacks {
  public:
    explicit WriteCallbacks(MbedoBleProvisioning* owner) : _owner(owner) {}
    void onWrite(BLECharacteristic* pChar) override {
      if (!_owner || !pChar) return;
      const uint8_t* data = pChar->getData();
      size_t len = pChar->getLength();
      if (data && len > 0) {
        _owner->appendBleChunk(data, len);
      }
    }
  private:
    MbedoBleProvisioning* _owner;
  };

  ServerCallbacks* _serverCbs;
  WriteCallbacks* _writeCbs;
#elif MBEDO_BLE_BACKEND_ARDUINOBLE
  BLEService* _bleService;
  BLEStringCharacteristic* _writeChar;
  BLEStringCharacteristic* _statusChar;
#endif

  inline void buildDeviceName();
  inline void appendBleChunk(const uint8_t* data, size_t len);
  inline void setStatus(const char* statusStr);
  inline void processPendingPayload();
};

inline MbedoBleProvisioning::MbedoBleProvisioning(const char* namePrefix)
  : _client(nullptr),
    _namePrefix(namePrefix && strlen(namePrefix) > 0 ? namePrefix : "MbedoConnect"),
    _status("idle"),
    _hasPending(false),
    _active(false),
    _autoStart(true),
    _autoStopOnConnect(true),
    _autoStopDelayMs(3000),
    _connectedSinceMs(0),
    _savedCallback(nullptr)
#if MBEDO_BLE_BACKEND_ESP32_LEGACY
    , _server(nullptr),
    _writeChar(nullptr),
    _statusChar(nullptr),
    _serverCbs(nullptr),
    _writeCbs(nullptr)
#elif MBEDO_BLE_BACKEND_ARDUINOBLE
    , _bleService(nullptr),
    _writeChar(nullptr),
    _statusChar(nullptr)
#endif
{}

inline MbedoBleProvisioning::~MbedoBleProvisioning() {
  stop();
}

inline void MbedoBleProvisioning::setAutoStartWhenUnprovisioned(bool enabled) {
  _autoStart = enabled;
}

inline void MbedoBleProvisioning::setAutoStopOnConnect(bool enabled, unsigned long delayMs) {
  _autoStopOnConnect = enabled;
  _autoStopDelayMs = delayMs;
}

inline void MbedoBleProvisioning::onCredentialsSaved(MbedoBleSavedCallback callback) {
  _savedCallback = callback;
}

inline void MbedoBleProvisioning::buildDeviceName() {
  _deviceName = _namePrefix;
#if defined(ESP32)
  uint8_t mac[6] = {0};
  WiFi.macAddress(mac);
  char suffix[8];
  snprintf(suffix, sizeof(suffix), "-%02X%02X", mac[4], mac[5]);
  _deviceName += suffix;
#endif
}

inline void MbedoBleProvisioning::setStatus(const char* statusStr) {
  _status = statusStr ? statusStr : "";
  if (!_active) return;
#if MBEDO_BLE_BACKEND_ESP32_V4
  if (_statusChar) {
    _statusChar.setValue(_status);
    _statusChar.notify();
  }
#elif MBEDO_BLE_BACKEND_ESP32_LEGACY
  if (_statusChar) {
    _statusChar->setValue(reinterpret_cast<const uint8_t*>(_status.c_str()), _status.length());
    _statusChar->notify();
  }
#elif MBEDO_BLE_BACKEND_ARDUINOBLE
  if (_statusChar) {
    _statusChar->writeValue(_status);
  }
#endif
}

inline void MbedoBleProvisioning::appendBleChunk(const uint8_t* data, size_t len) {
  if (!data || len == 0) return;
  for (size_t i = 0; i < len; i++) {
    char c = static_cast<char>(data[i]);
    if (c == '\r') continue;
    if (_rxAccum.length() < 512) {
      _rxAccum += c;
    }
    if (c == '\n' || c == '}') {
      String trimmed = _rxAccum;
      trimmed.trim();
      if (trimmed.endsWith(F("}")) && trimmed.indexOf('{') >= 0) {
        _pendingPayload = trimmed;
        _hasPending = true;
        _rxAccum = "";
      }
    }
  }
}

inline bool MbedoBleProvisioning::begin(MbedoConnect& client) {
  _client = &client;
  buildDeviceName();
  if (_autoStart && client.getClientId().length() == 0) {
    return start();
  }
  return true;
}

inline bool MbedoBleProvisioning::start() {
  if (_active) return true;
  buildDeviceName();

#if MBEDO_BLE_BACKEND_ESP32_V4
  if (!BLE.begin(_deviceName)) {
    Serial.println(F("[MbedoBle] BLE.begin failed."));
    return false;
  }
  BLEServer server = BLE.createServer();
  if (!server) {
    Serial.println(F("[MbedoBle] BLE.createServer failed."));
    return false;
  }
  server.onDisconnect([this](BLEServer srv, const BLEConnInfo&, uint8_t) {
    if (_active) {
      srv.startAdvertising();
    }
  });

  BLEService svc = server.createService(BLEUUID(MBEDO_BLE_SERVICE_UUID));
  if (!svc) return false;

  _writeChar = svc.createCharacteristic(
    BLEUUID(MBEDO_BLE_WRITE_CHAR_UUID),
    BLEProperty::Write | BLEProperty::WriteNR,
    BLEPermission::WriteOpen
  );
  if (_writeChar) {
    _writeChar.onWrite([this](BLECharacteristic chr, const BLEConnInfo&) {
      size_t len = 0;
      const uint8_t* data = chr.getValue(&len);
      if (data && len > 0) {
        appendBleChunk(data, len);
      }
    });
  }

  _statusChar = svc.createCharacteristic(
    BLEUUID(MBEDO_BLE_STATUS_CHAR_UUID),
    BLEProperty::Read | BLEProperty::Notify,
    BLEPermission::ReadOpen
  );
  if (_statusChar) {
    _statusChar.setValue(_status);
  }

  if (!server.start()) {
    Serial.println(F("[MbedoBle] BLEServer start failed."));
    return false;
  }

  BLEAdvertising adv = BLE.getAdvertising();
  adv.addServiceUUID(BLEUUID(MBEDO_BLE_SERVICE_UUID));
  adv.start();
#elif MBEDO_BLE_BACKEND_ESP32_LEGACY
  BLEDevice::init(_deviceName.c_str());
  _server = BLEDevice::createServer();
  _serverCbs = new ServerCallbacks(this);
  _server->setCallbacks(_serverCbs);

  BLEService* service = _server->createService(MBEDO_BLE_SERVICE_UUID);
  _writeChar = service->createCharacteristic(
    MBEDO_BLE_WRITE_CHAR_UUID,
    BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR
  );
  _writeCbs = new WriteCallbacks(this);
  _writeChar->setCallbacks(_writeCbs);

  _statusChar = service->createCharacteristic(
    MBEDO_BLE_STATUS_CHAR_UUID,
    BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
  );
  _statusChar->addDescriptor(new BLE2902());
  _statusChar->setValue(reinterpret_cast<const uint8_t*>(_status.c_str()), _status.length());

  service->start();
  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(MBEDO_BLE_SERVICE_UUID);
  adv->setScanResponse(true);
  BLEDevice::startAdvertising();
#elif MBEDO_BLE_BACKEND_ARDUINOBLE
  if (!BLE.begin()) {
    Serial.println(F("[MbedoBle] BLE.begin failed."));
    return false;
  }
  BLE.setLocalName(_deviceName.c_str());
  _bleService = new BLEService(MBEDO_BLE_SERVICE_UUID);
  _writeChar = new BLEStringCharacteristic(MBEDO_BLE_WRITE_CHAR_UUID, BLEWrite | BLEWriteWithoutResponse, 240);
  _statusChar = new BLEStringCharacteristic(MBEDO_BLE_STATUS_CHAR_UUID, BLERead | BLENotify, 32);
  _bleService->addCharacteristic(*_writeChar);
  _bleService->addCharacteristic(*_statusChar);
  BLE.addService(*_bleService);
  BLE.setAdvertisedService(*_bleService);
  _statusChar->writeValue(_status);
  BLE.advertise();
#endif

  _active = true;
  _connectedSinceMs = 0;
  Serial.print(F("[MbedoBle] Provisioning active -> "));
  Serial.println(_deviceName);
  return true;
}

inline void MbedoBleProvisioning::stop() {
  if (!_active) return;
#if MBEDO_BLE_BACKEND_ESP32_V4
  BLE.stopAdvertising();
  BLE.end(false);
  _writeChar = BLECharacteristic();
  _statusChar = BLECharacteristic();
#elif MBEDO_BLE_BACKEND_ESP32_LEGACY
  BLEDevice::getAdvertising()->stop();
  BLEDevice::deinit(false);
  delete _serverCbs;
  delete _writeCbs;
  _serverCbs = nullptr;
  _writeCbs = nullptr;
  _server = nullptr;
  _writeChar = nullptr;
  _statusChar = nullptr;
#elif MBEDO_BLE_BACKEND_ARDUINOBLE
  BLE.stopAdvertise();
  BLE.end();
  delete _writeChar;
  delete _statusChar;
  delete _bleService;
  _writeChar = nullptr;
  _statusChar = nullptr;
  _bleService = nullptr;
#endif
  _active = false;
  Serial.println(F("[MbedoBle] Provisioning stopped."));
}

inline void MbedoBleProvisioning::processPendingPayload() {
  if (!_hasPending) return;
  String payload = _pendingPayload;
  _hasPending = false;
  _pendingPayload = "";

  if (payload.startsWith(F("MBEDO_PROVISION:"))) {
    payload = payload.substring(strlen("MBEDO_PROVISION:"));
  }

  int braceIdx = payload.indexOf('{');
  if (braceIdx > 0) {
    payload = payload.substring(braceIdx);
  }

#if ARDUINOJSON_VERSION_MAJOR >= 7
  JsonDocument doc;
#else
  StaticJsonDocument<512> doc;
#endif
  DeserializationError err = deserializeJson(doc, payload);
  if (err) {
    setStatus("error:json");
    return;
  }

  const char* id = doc["id"] | doc["clientId"] | "";
  const char* secret = doc["secret"] | doc["clientSecret"] | "";
  const char* ssid = doc["ssid"] | "";
  const char* pass = doc["pass"] | doc["password"] | "";
  const char* url = doc["serverUrl"] | "";

  if (strlen(id) == 0 || strlen(secret) == 0 || strlen(ssid) == 0) {
    setStatus("error:missing_fields");
    return;
  }

  setStatus("saved");
  if (_savedCallback) {
    _savedCallback(id, secret, ssid, pass, strlen(url) > 0 ? url : nullptr);
  }

  if (_client) {
#if defined(ESP32)
    _client->saveCredentials(id, secret, ssid, pass, strlen(url) > 0 ? url : nullptr);
    _client->beginFromPreferences();
#else
    _client->begin(id, secret, ssid, pass, strlen(url) > 0 ? url : MBEDO_DEFAULT_SERVER_URL);
#endif
    if (_client->isConnected()) {
      setStatus("connected");
    }
  }
}

inline void MbedoBleProvisioning::loop(MbedoConnect& client) {
  if (!_active) return;

#if MBEDO_BLE_BACKEND_ARDUINOBLE
  BLE.poll();
  if (_writeChar && _writeChar->written()) {
    String val = _writeChar->value();
    if (val.length() > 0) {
      appendBleChunk(reinterpret_cast<const uint8_t*>(val.c_str()), val.length());
    }
  }
#endif

  processPendingPayload();

  if (_autoStopOnConnect && client.getClientId().length() > 0 && client.isConnected()) {
    if (_connectedSinceMs == 0) {
      setStatus("connected");
      _connectedSinceMs = millis();
    } else if (millis() - _connectedSinceMs >= _autoStopDelayMs) {
      stop();
    }
  }
}

#endif
