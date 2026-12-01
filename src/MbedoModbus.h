#pragma once

#include <Arduino.h>
#include "MbedoConnect.h"
#include "MbedoAdapter.h"

#if defined(ESP32)
  #include <WiFi.h>
#elif defined(ESP8266)
  #include <ESP8266WiFi.h>
#elif defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS)
  #include <WiFiS3.h>
#else
  #include <WiFi.h>
#endif

enum MbedoModbusDataType : uint8_t {
  MBEDO_MB_BOOL = 0,
  MBEDO_MB_UINT16,
  MBEDO_MB_INT16,
  MBEDO_MB_UINT32_BE,
  MBEDO_MB_INT32_BE,
  MBEDO_MB_FLOAT32_BE,
  MBEDO_MB_FLOAT32_LE_WORDS
};

enum MbedoModbusWriteType : uint8_t {
  MBEDO_MB_WRITE_COIL = 0,
  MBEDO_MB_WRITE_REG_U16,
  MBEDO_MB_WRITE_REG_S16
};

/**
 * Shared Modbus register/coil mapping, PDU codec, and command routing engine.
 * Subclassed by MbedoModbusRTU (RS-485/UART) and MbedoModbusTCP (TCP port 502).
 */
class MbedoModbusBase : public IMbedoProtocolAdapter {
public:
  MbedoModbusBase();

  bool begin(MbedoConnect& client) override;
  void loop(MbedoConnect& client) override;
  void collectTelemetry(MbedoConnect& client) override;
  bool handleCommand(const char* key, JsonVariantConst value) override;

  // Telemetry read bindings (FC01/02/03/04)
  bool mapCoil(uint8_t slaveId, uint16_t addr, const char* telemetryKey);
  bool mapDiscreteInput(uint8_t slaveId, uint16_t addr, const char* telemetryKey);
  bool mapHoldingU16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f);
  bool mapHoldingS16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f);
  bool mapInputU16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f);
  bool mapInputS16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f);
  bool mapHoldingU32(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f);
  bool mapInputU32(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f);
  bool mapHoldingFloat(uint8_t slaveId, uint16_t addr, const char* telemetryKey, bool swapWords = false, float scale = 1.0f, float offset = 0.0f);
  bool mapInputFloat(uint8_t slaveId, uint16_t addr, const char* telemetryKey, bool swapWords = false, float scale = 1.0f, float offset = 0.0f);

  // Cloud command -> Modbus write bindings (FC05/FC06)
  bool bindCoilCommand(uint8_t slaveId, uint16_t addr, const char* commandKey);
  bool bindRegisterCommand(uint8_t slaveId, uint16_t addr, const char* commandKey, float scale = 1.0f, bool isSigned = false);

  // Direct synchronous Modbus operations
  bool writeCoil(uint8_t slaveId, uint16_t addr, bool on);
  bool writeRegister(uint8_t slaveId, uint16_t addr, uint16_t value);
  bool writeMultipleCoils(uint8_t slaveId, uint16_t addr, uint16_t count, const uint8_t* packedBits);
  bool writeMultipleRegisters(uint8_t slaveId, uint16_t addr, uint16_t count, const uint16_t* values);
  bool readRegisters(uint8_t slaveId, uint8_t functionCode, uint16_t addr, uint16_t count, uint16_t* outRegs);

  void setPollInterval(unsigned long intervalMs);
  void setInterFrameDelay(uint16_t delayMs);
  void setResponseTimeout(uint16_t timeoutMs);

  bool readCachedPoint(uint8_t index, float& outValue) const;
  uint8_t getPointCount() const { return _readCount; }
  uint8_t getLastException() const { return _lastException; }
  uint32_t getErrorCount() const { return _errorCount; }

protected:
  struct ReadBinding {
    uint8_t slaveId;
    uint8_t functionCode;
    uint16_t address;
    MbedoModbusDataType dataType;
    float scale;
    float offset;
    String key;
    bool valid;
    bool boolVal;
    float numVal;
  };

  struct WriteBinding {
    uint8_t slaveId;
    MbedoModbusWriteType writeType;
    uint16_t address;
    float scale;
    String key;
  };

  ReadBinding _reads[MBEDO_MODBUS_MAX_POINTS];
  uint8_t _readCount;
  WriteBinding _writes[MBEDO_MODBUS_MAX_COMMANDS];
  uint8_t _writeCount;

  unsigned long _pollIntervalMs;
  unsigned long _lastScanStartMs;
  unsigned long _lastStepMs;
  uint16_t _interFrameMs;
  uint16_t _timeoutMs;
  uint8_t _scanIndex;
  bool _scanActive;

  uint8_t _lastException;
  uint32_t _errorCount;

  bool addReadBinding(
    uint8_t slaveId,
    uint8_t fc,
    uint16_t addr,
    MbedoModbusDataType type,
    const char* key,
    float scale,
    float offset
  );

  bool pollSinglePoint(ReadBinding& binding);

  virtual bool transactPdu(
    uint8_t slaveId,
    const uint8_t* reqPdu,
    size_t reqLen,
    uint8_t* respPdu,
    size_t maxRespLen,
    size_t& outRespLen
  ) = 0;
};

/**
 * Modbus RTU (RS-485 / UART) master adapter.
 * Initialize your Serial port (e.g. Serial2.begin(9600, SERIAL_8N1, rx, tx)) before Mbedo.addAdapter().
 */
class MbedoModbusRTU : public MbedoModbusBase {
public:
  explicit MbedoModbusRTU(Stream& serial, int8_t deRePin = -1);

  const char* name() const override { return "modbus-rtu"; }
  bool begin(MbedoConnect& client) override;
  void setTurnaroundDelayUs(uint16_t delayUs);

protected:
  bool transactPdu(
    uint8_t slaveId,
    const uint8_t* reqPdu,
    size_t reqLen,
    uint8_t* respPdu,
    size_t maxRespLen,
    size_t& outRespLen
  ) override;

private:
  Stream& _serial;
  int8_t _deRePin;
  uint16_t _turnaroundUs;

  static uint16_t computeCrc16(const uint8_t* data, size_t len);
  void setTransmitMode(bool tx);
};

/**
 * Modbus TCP (MBAP over WiFiClient, port 502) client adapter.
 */
class MbedoModbusTCP : public MbedoModbusBase {
public:
  MbedoModbusTCP(const char* host, uint16_t port = 502);
  MbedoModbusTCP(IPAddress ip, uint16_t port = 502);

  const char* name() const override { return "modbus-tcp"; }
  bool begin(MbedoConnect& client) override;
  void setEndpoint(const char* host, uint16_t port = 502);
  void disconnect();

protected:
  bool transactPdu(
    uint8_t slaveId,
    const uint8_t* reqPdu,
    size_t reqLen,
    uint8_t* respPdu,
    size_t maxRespLen,
    size_t& outRespLen
  ) override;

private:
  String _host;
  uint16_t _port;
  uint16_t _transactionId;
  WiFiClient _tcp;

  bool ensureConnected();
  bool readExact(uint8_t* dst, size_t len);
};
