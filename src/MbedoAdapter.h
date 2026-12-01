#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

class MbedoConnect;

/**
 * Abstract southbound fieldbus / local protocol adapter (e.g. Modbus RTU/TCP,
 * ESP-NOW gateway, CAN/TWAI, BLE GATT) plugged into MbedoConnect via addAdapter().
 */
class IMbedoProtocolAdapter {
public:
  virtual ~IMbedoProtocolAdapter() {}

  virtual const char* name() const = 0;
  virtual bool begin(MbedoConnect& client) = 0;
  virtual void loop(MbedoConnect& client) = 0;

  // Populate latest adapter readings into client before telemetry upload.
  virtual void collectTelemetry(MbedoConnect& client) { (void)client; }

  // Handle an incoming cloud/Spaces command key; return true if consumed.
  virtual bool handleCommand(const char* key, JsonVariantConst value) {
    (void)key;
    (void)value;
    return false;
  }
};
