#pragma once

#include <Arduino.h>
#include "MbedoBoard.h"
#include "MbedoConnect.h"
#include "MbedoAdapter.h"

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

namespace mbedo_modbus_detail {
static inline uint16_t wordCountForType(MbedoModbusDataType type) {
  switch (type) {
    case MBEDO_MB_UINT32_BE:
    case MBEDO_MB_INT32_BE:
    case MBEDO_MB_FLOAT32_BE:
    case MBEDO_MB_FLOAT32_LE_WORDS:
      return 2;
    default:
      return 1;
  }
}

static inline uint16_t readU16BE(const uint8_t* p) {
  return (static_cast<uint16_t>(p[0]) << 8) | static_cast<uint16_t>(p[1]);
}

static inline void writeU16BE(uint8_t* p, uint16_t v) {
  p[0] = static_cast<uint8_t>((v >> 8) & 0xFF);
  p[1] = static_cast<uint8_t>(v & 0xFF);
}
}  // namespace mbedo_modbus_detail

/**
 * Header-only shared Modbus register/coil mapping, PDU codec, and command routing engine.
 * Subclassed by MbedoModbusRTU (RS-485/UART) and MbedoModbusTCP (TCP port 502).
 */
class MbedoModbusBase : public IMbedoProtocolAdapter {
public:
  inline MbedoModbusBase();

  inline bool begin(MbedoConnect& client) override;
  inline void loop(MbedoConnect& client) override;
  inline void collectTelemetry(MbedoConnect& client) override;
  inline bool handleCommand(const char* key, JsonVariantConst value) override;

  // Telemetry read bindings (FC01/02/03/04)
  inline bool mapCoil(uint8_t slaveId, uint16_t addr, const char* telemetryKey);
  inline bool mapDiscreteInput(uint8_t slaveId, uint16_t addr, const char* telemetryKey);
  inline bool mapHoldingU16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f);
  inline bool mapHoldingS16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f);
  inline bool mapInputU16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f);
  inline bool mapInputS16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f);
  inline bool mapHoldingU32(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f);
  inline bool mapInputU32(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f);
  inline bool mapHoldingFloat(uint8_t slaveId, uint16_t addr, const char* telemetryKey, bool swapWords = false, float scale = 1.0f, float offset = 0.0f);
  inline bool mapInputFloat(uint8_t slaveId, uint16_t addr, const char* telemetryKey, bool swapWords = false, float scale = 1.0f, float offset = 0.0f);

  // Cloud command -> Modbus write bindings (FC05/FC06)
  inline bool bindCoilCommand(uint8_t slaveId, uint16_t addr, const char* commandKey);
  inline bool bindRegisterCommand(uint8_t slaveId, uint16_t addr, const char* commandKey, float scale = 1.0f, bool isSigned = false);

  // Direct synchronous Modbus operations
  inline bool writeCoil(uint8_t slaveId, uint16_t addr, bool on);
  inline bool writeRegister(uint8_t slaveId, uint16_t addr, uint16_t value);
  inline bool writeMultipleCoils(uint8_t slaveId, uint16_t addr, uint16_t count, const uint8_t* packedBits);
  inline bool writeMultipleRegisters(uint8_t slaveId, uint16_t addr, uint16_t count, const uint16_t* values);
  inline bool readRegisters(uint8_t slaveId, uint8_t functionCode, uint16_t addr, uint16_t count, uint16_t* outRegs);

  inline void setPollInterval(unsigned long intervalMs);
  inline void setInterFrameDelay(uint16_t delayMs);
  inline void setResponseTimeout(uint16_t timeoutMs);

  inline bool readCachedPoint(uint8_t index, float& outValue) const;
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

  inline bool addReadBinding(
    uint8_t slaveId,
    uint8_t fc,
    uint16_t addr,
    MbedoModbusDataType type,
    const char* key,
    float scale,
    float offset
  );

  inline bool pollSinglePoint(ReadBinding& binding);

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
 * Header-only Modbus RTU (RS-485 / UART) master adapter.
 * Initialize your Serial port (e.g. Serial2.begin(9600, SERIAL_8N1, rx, tx)) before Mbedo.addAdapter().
 */
class MbedoModbusRTU : public MbedoModbusBase {
public:
  inline explicit MbedoModbusRTU(Stream& serial, int8_t deRePin = -1);

  const char* name() const override { return "modbus-rtu"; }
  inline bool begin(MbedoConnect& client) override;
  inline void setTurnaroundDelayUs(uint16_t delayUs);

protected:
  inline bool transactPdu(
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

  static inline uint16_t computeCrc16(const uint8_t* data, size_t len);
  inline void setTransmitMode(bool tx);
};

/**
 * Header-only Modbus TCP (MBAP over Arduino Client / WiFiClient / EthernetClient, port 502) adapter.
 */
class MbedoModbusTCP : public MbedoModbusBase {
public:
  inline MbedoModbusTCP(const char* host, uint16_t port = 502);
  inline MbedoModbusTCP(IPAddress ip, uint16_t port = 502);

  const char* name() const override { return "modbus-tcp"; }
  inline bool begin(MbedoConnect& client) override;
  inline void setEndpoint(const char* host, uint16_t port = 502);
  inline void setClient(Client& tcpClient);
  inline void disconnect();

protected:
  inline bool transactPdu(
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
  Client* _customTcp;
#if MBEDO_HAS_WIFI
  WiFiClient _tcp;
#endif

  inline Client* activeClient();
  inline bool ensureConnected();
  inline bool readExact(uint8_t* dst, size_t len);
};

// ---------------------------------------------------------------------------
// Inline implementations
// ---------------------------------------------------------------------------

inline MbedoModbusBase::MbedoModbusBase()
  : _readCount(0),
    _writeCount(0),
    _pollIntervalMs(2000),
    _lastScanStartMs(0),
    _lastStepMs(0),
    _interFrameMs(20),
    _timeoutMs(500),
    _scanIndex(0),
    _scanActive(false),
    _lastException(0),
    _errorCount(0) {}

inline bool MbedoModbusBase::begin(MbedoConnect& client) {
  (void)client;
  _lastScanStartMs = 0;
  _scanIndex = 0;
  _scanActive = (_readCount > 0);
  return true;
}

inline void MbedoModbusBase::setPollInterval(unsigned long intervalMs) {
  _pollIntervalMs = intervalMs;
}

inline void MbedoModbusBase::setInterFrameDelay(uint16_t delayMs) {
  _interFrameMs = delayMs;
}

inline void MbedoModbusBase::setResponseTimeout(uint16_t timeoutMs) {
  _timeoutMs = timeoutMs >= 50 ? timeoutMs : 50;
}

inline bool MbedoModbusBase::addReadBinding(
  uint8_t slaveId,
  uint8_t fc,
  uint16_t addr,
  MbedoModbusDataType type,
  const char* key,
  float scale,
  float offset
) {
  if (!key || strlen(key) == 0 || _readCount >= MBEDO_MODBUS_MAX_POINTS) {
    return false;
  }
  ReadBinding& b = _reads[_readCount++];
  b.slaveId = slaveId;
  b.functionCode = fc;
  b.address = addr;
  b.dataType = type;
  b.scale = scale;
  b.offset = offset;
  b.key = key;
  b.valid = false;
  b.boolVal = false;
  b.numVal = 0.0f;
  return true;
}

inline bool MbedoModbusBase::mapCoil(uint8_t slaveId, uint16_t addr, const char* telemetryKey) {
  return addReadBinding(slaveId, 0x01, addr, MBEDO_MB_BOOL, telemetryKey, 1.0f, 0.0f);
}

inline bool MbedoModbusBase::mapDiscreteInput(uint8_t slaveId, uint16_t addr, const char* telemetryKey) {
  return addReadBinding(slaveId, 0x02, addr, MBEDO_MB_BOOL, telemetryKey, 1.0f, 0.0f);
}

inline bool MbedoModbusBase::mapHoldingU16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale, float offset) {
  return addReadBinding(slaveId, 0x03, addr, MBEDO_MB_UINT16, telemetryKey, scale, offset);
}

inline bool MbedoModbusBase::mapHoldingS16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale, float offset) {
  return addReadBinding(slaveId, 0x03, addr, MBEDO_MB_INT16, telemetryKey, scale, offset);
}

inline bool MbedoModbusBase::mapInputU16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale, float offset) {
  return addReadBinding(slaveId, 0x04, addr, MBEDO_MB_UINT16, telemetryKey, scale, offset);
}

inline bool MbedoModbusBase::mapInputS16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale, float offset) {
  return addReadBinding(slaveId, 0x04, addr, MBEDO_MB_INT16, telemetryKey, scale, offset);
}

inline bool MbedoModbusBase::mapHoldingU32(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale, float offset) {
  return addReadBinding(slaveId, 0x03, addr, MBEDO_MB_UINT32_BE, telemetryKey, scale, offset);
}

inline bool MbedoModbusBase::mapInputU32(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale, float offset) {
  return addReadBinding(slaveId, 0x04, addr, MBEDO_MB_UINT32_BE, telemetryKey, scale, offset);
}

inline bool MbedoModbusBase::mapHoldingFloat(uint8_t slaveId, uint16_t addr, const char* telemetryKey, bool swapWords, float scale, float offset) {
  return addReadBinding(
    slaveId,
    0x03,
    addr,
    swapWords ? MBEDO_MB_FLOAT32_LE_WORDS : MBEDO_MB_FLOAT32_BE,
    telemetryKey,
    scale,
    offset
  );
}

inline bool MbedoModbusBase::mapInputFloat(uint8_t slaveId, uint16_t addr, const char* telemetryKey, bool swapWords, float scale, float offset) {
  return addReadBinding(
    slaveId,
    0x04,
    addr,
    swapWords ? MBEDO_MB_FLOAT32_LE_WORDS : MBEDO_MB_FLOAT32_BE,
    telemetryKey,
    scale,
    offset
  );
}

inline bool MbedoModbusBase::bindCoilCommand(uint8_t slaveId, uint16_t addr, const char* commandKey) {
  if (!commandKey || strlen(commandKey) == 0 || _writeCount >= MBEDO_MODBUS_MAX_COMMANDS) {
    return false;
  }
  WriteBinding& w = _writes[_writeCount++];
  w.slaveId = slaveId;
  w.writeType = MBEDO_MB_WRITE_COIL;
  w.address = addr;
  w.scale = 1.0f;
  w.key = commandKey;
  return true;
}

inline bool MbedoModbusBase::bindRegisterCommand(uint8_t slaveId, uint16_t addr, const char* commandKey, float scale, bool isSigned) {
  if (!commandKey || strlen(commandKey) == 0 || _writeCount >= MBEDO_MODBUS_MAX_COMMANDS) {
    return false;
  }
  WriteBinding& w = _writes[_writeCount++];
  w.slaveId = slaveId;
  w.writeType = isSigned ? MBEDO_MB_WRITE_REG_S16 : MBEDO_MB_WRITE_REG_U16;
  w.address = addr;
  w.scale = (scale != 0.0f) ? scale : 1.0f;
  w.key = commandKey;
  return true;
}

inline bool MbedoModbusBase::readCachedPoint(uint8_t index, float& outValue) const {
  if (index >= _readCount || !_reads[index].valid) return false;
  outValue = _reads[index].dataType == MBEDO_MB_BOOL
    ? (_reads[index].boolVal ? 1.0f : 0.0f)
    : _reads[index].numVal;
  return true;
}

inline void MbedoModbusBase::loop(MbedoConnect& client) {
  (void)client;
  if (_readCount == 0) return;

  unsigned long now = millis();
  if (!_scanActive) {
    if (_pollIntervalMs == 0 || now - _lastScanStartMs >= _pollIntervalMs) {
      _lastScanStartMs = now;
      _scanIndex = 0;
      _scanActive = true;
    } else {
      return;
    }
  }

  if (now - _lastStepMs < _interFrameMs) {
    return;
  }
  _lastStepMs = now;

  pollSinglePoint(_reads[_scanIndex]);
  _scanIndex++;
  if (_scanIndex >= _readCount) {
    _scanIndex = 0;
    _scanActive = false;
  }
}

inline void MbedoModbusBase::collectTelemetry(MbedoConnect& client) {
  for (uint8_t i = 0; i < _readCount; i++) {
    const ReadBinding& b = _reads[i];
    if (!b.valid) continue;
    if (b.dataType == MBEDO_MB_BOOL) {
      client.set(b.key.c_str(), b.boolVal);
    } else {
      client.set(b.key.c_str(), b.numVal);
    }
  }
}

inline bool MbedoModbusBase::handleCommand(const char* key, JsonVariantConst value) {
  if (!key) return false;
  bool matched = false;
  for (uint8_t i = 0; i < _writeCount; i++) {
    const WriteBinding& w = _writes[i];
    if (w.key != key) continue;
    matched = true;

    if (w.writeType == MBEDO_MB_WRITE_COIL) {
      writeCoil(w.slaveId, w.address, MbedoConnect::isOn(value));
    } else {
      float scaled = value.as<float>() / w.scale;
      long rounded = static_cast<long>(scaled >= 0.0f ? (scaled + 0.5f) : (scaled - 0.5f));
      if (w.writeType == MBEDO_MB_WRITE_REG_S16) {
        if (rounded < -32768L) rounded = -32768L;
        if (rounded > 32767L) rounded = 32767L;
        writeRegister(w.slaveId, w.address, static_cast<uint16_t>(static_cast<int16_t>(rounded)));
      } else {
        if (rounded < 0L) rounded = 0L;
        if (rounded > 65535L) rounded = 65535L;
        writeRegister(w.slaveId, w.address, static_cast<uint16_t>(rounded));
      }
    }
  }
  return matched;
}

inline bool MbedoModbusBase::pollSinglePoint(ReadBinding& b) {
  uint16_t count = mbedo_modbus_detail::wordCountForType(b.dataType);
  uint8_t req[5];
  req[0] = b.functionCode;
  mbedo_modbus_detail::writeU16BE(&req[1], b.address);
  mbedo_modbus_detail::writeU16BE(&req[3], count);

  uint8_t resp[32];
  size_t respLen = 0;
  if (!transactPdu(b.slaveId, req, sizeof(req), resp, sizeof(resp), respLen)) {
    _errorCount++;
    return false;
  }

  if (respLen < 2) {
    _errorCount++;
    return false;
  }
  if (resp[0] == (b.functionCode | 0x80)) {
    _lastException = resp[1];
    _errorCount++;
    return false;
  }
  if (resp[0] != b.functionCode) {
    _errorCount++;
    return false;
  }

  uint8_t byteCount = resp[1];
  if (respLen < static_cast<size_t>(2 + byteCount)) {
    _errorCount++;
    return false;
  }

  if (b.dataType == MBEDO_MB_BOOL) {
    if (byteCount < 1) {
      _errorCount++;
      return false;
    }
    b.boolVal = (resp[2] & 0x01) != 0;
    b.numVal = b.boolVal ? 1.0f : 0.0f;
    b.valid = true;
    return true;
  }

  uint8_t expectedBytes = static_cast<uint8_t>(count * 2);
  if (byteCount < expectedBytes) {
    _errorCount++;
    return false;
  }

  const uint8_t* payload = &resp[2];
  float raw = 0.0f;
  switch (b.dataType) {
    case MBEDO_MB_UINT16:
      raw = static_cast<float>(mbedo_modbus_detail::readU16BE(payload));
      break;
    case MBEDO_MB_INT16:
      raw = static_cast<float>(static_cast<int16_t>(mbedo_modbus_detail::readU16BE(payload)));
      break;
    case MBEDO_MB_UINT32_BE: {
      uint32_t u32 = (static_cast<uint32_t>(mbedo_modbus_detail::readU16BE(payload)) << 16) |
                     static_cast<uint32_t>(mbedo_modbus_detail::readU16BE(payload + 2));
      raw = static_cast<float>(u32);
      break;
    }
    case MBEDO_MB_INT32_BE: {
      uint32_t u32 = (static_cast<uint32_t>(mbedo_modbus_detail::readU16BE(payload)) << 16) |
                     static_cast<uint32_t>(mbedo_modbus_detail::readU16BE(payload + 2));
      raw = static_cast<float>(static_cast<int32_t>(u32));
      break;
    }
    case MBEDO_MB_FLOAT32_BE:
    case MBEDO_MB_FLOAT32_LE_WORDS: {
      uint16_t w0 = mbedo_modbus_detail::readU16BE(payload);
      uint16_t w1 = mbedo_modbus_detail::readU16BE(payload + 2);
      uint32_t bits = (b.dataType == MBEDO_MB_FLOAT32_LE_WORDS)
        ? ((static_cast<uint32_t>(w1) << 16) | static_cast<uint32_t>(w0))
        : ((static_cast<uint32_t>(w0) << 16) | static_cast<uint32_t>(w1));
      memcpy(&raw, &bits, sizeof(raw));
      break;
    }
    default:
      return false;
  }

  b.numVal = raw * b.scale + b.offset;
  b.valid = true;
  return true;
}

inline bool MbedoModbusBase::writeCoil(uint8_t slaveId, uint16_t addr, bool on) {
  uint8_t req[5];
  req[0] = 0x05;
  mbedo_modbus_detail::writeU16BE(&req[1], addr);
  mbedo_modbus_detail::writeU16BE(&req[3], on ? 0xFF00 : 0x0000);

  uint8_t resp[16];
  size_t respLen = 0;
  if (!transactPdu(slaveId, req, sizeof(req), resp, sizeof(resp), respLen)) {
    _errorCount++;
    return false;
  }
  if (respLen >= 2 && resp[0] == 0x85) {
    _lastException = resp[1];
    _errorCount++;
    return false;
  }
  return respLen >= 5 && resp[0] == 0x05;
}

inline bool MbedoModbusBase::writeRegister(uint8_t slaveId, uint16_t addr, uint16_t value) {
  uint8_t req[5];
  req[0] = 0x06;
  mbedo_modbus_detail::writeU16BE(&req[1], addr);
  mbedo_modbus_detail::writeU16BE(&req[3], value);

  uint8_t resp[16];
  size_t respLen = 0;
  if (!transactPdu(slaveId, req, sizeof(req), resp, sizeof(resp), respLen)) {
    _errorCount++;
    return false;
  }
  if (respLen >= 2 && resp[0] == 0x86) {
    _lastException = resp[1];
    _errorCount++;
    return false;
  }
  return respLen >= 5 && resp[0] == 0x06;
}

inline bool MbedoModbusBase::writeMultipleCoils(uint8_t slaveId, uint16_t addr, uint16_t count, const uint8_t* packedBits) {
  if (!packedBits || count == 0 || count > 256) return false;
  uint8_t byteCount = static_cast<uint8_t>((count + 7) / 8);
  uint8_t req[40];
  if (static_cast<size_t>(6 + byteCount) > sizeof(req)) return false;

  req[0] = 0x0F;
  mbedo_modbus_detail::writeU16BE(&req[1], addr);
  mbedo_modbus_detail::writeU16BE(&req[3], count);
  req[5] = byteCount;
  memcpy(&req[6], packedBits, byteCount);

  uint8_t resp[16];
  size_t respLen = 0;
  if (!transactPdu(slaveId, req, static_cast<size_t>(6 + byteCount), resp, sizeof(resp), respLen)) {
    _errorCount++;
    return false;
  }
  if (respLen >= 2 && resp[0] == 0x8F) {
    _lastException = resp[1];
    _errorCount++;
    return false;
  }
  return respLen >= 5 && resp[0] == 0x0F;
}

inline bool MbedoModbusBase::writeMultipleRegisters(uint8_t slaveId, uint16_t addr, uint16_t count, const uint16_t* values) {
  if (!values || count == 0 || count > 32) return false;
  uint8_t byteCount = static_cast<uint8_t>(count * 2);
  uint8_t req[72];
  if (static_cast<size_t>(6 + byteCount) > sizeof(req)) return false;

  req[0] = 0x10;
  mbedo_modbus_detail::writeU16BE(&req[1], addr);
  mbedo_modbus_detail::writeU16BE(&req[3], count);
  req[5] = byteCount;
  for (uint16_t i = 0; i < count; i++) {
    mbedo_modbus_detail::writeU16BE(&req[6 + i * 2], values[i]);
  }

  uint8_t resp[16];
  size_t respLen = 0;
  if (!transactPdu(slaveId, req, static_cast<size_t>(6 + byteCount), resp, sizeof(resp), respLen)) {
    _errorCount++;
    return false;
  }
  if (respLen >= 2 && resp[0] == 0x90) {
    _lastException = resp[1];
    _errorCount++;
    return false;
  }
  return respLen >= 5 && resp[0] == 0x10;
}

inline bool MbedoModbusBase::readRegisters(uint8_t slaveId, uint8_t functionCode, uint16_t addr, uint16_t count, uint16_t* outRegs) {
  if (!outRegs || count == 0 || count > 32) return false;
  uint8_t req[5];
  req[0] = functionCode;
  mbedo_modbus_detail::writeU16BE(&req[1], addr);
  mbedo_modbus_detail::writeU16BE(&req[3], count);

  uint8_t resp[72];
  size_t respLen = 0;
  if (!transactPdu(slaveId, req, sizeof(req), resp, sizeof(resp), respLen)) {
    _errorCount++;
    return false;
  }
  if (respLen >= 2 && resp[0] == (functionCode | 0x80)) {
    _lastException = resp[1];
    _errorCount++;
    return false;
  }
  if (respLen < static_cast<size_t>(2 + count * 2) || resp[0] != functionCode) {
    _errorCount++;
    return false;
  }
  for (uint16_t i = 0; i < count; i++) {
    outRegs[i] = mbedo_modbus_detail::readU16BE(&resp[2 + i * 2]);
  }
  return true;
}

inline MbedoModbusRTU::MbedoModbusRTU(Stream& serial, int8_t deRePin)
  : _serial(serial), _deRePin(deRePin), _turnaroundUs(100) {
  _timeoutMs = 300;
}

inline bool MbedoModbusRTU::begin(MbedoConnect& client) {
  if (_deRePin >= 0) {
    pinMode(_deRePin, OUTPUT);
    digitalWrite(_deRePin, LOW);
  }
  return MbedoModbusBase::begin(client);
}

inline void MbedoModbusRTU::setTurnaroundDelayUs(uint16_t delayUs) {
  _turnaroundUs = delayUs;
}

inline void MbedoModbusRTU::setTransmitMode(bool tx) {
  if (_deRePin >= 0) {
    digitalWrite(_deRePin, tx ? HIGH : LOW);
    if (_turnaroundUs > 0) {
      delayMicroseconds(_turnaroundUs);
    }
  }
}

inline uint16_t MbedoModbusRTU::computeCrc16(const uint8_t* data, size_t len) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; bit++) {
      if (crc & 0x0001) {
        crc = (crc >> 1) ^ 0xA001;
      } else {
        crc >>= 1;
      }
    }
  }
  return crc;
}

inline bool MbedoModbusRTU::transactPdu(
  uint8_t slaveId,
  const uint8_t* reqPdu,
  size_t reqLen,
  uint8_t* respPdu,
  size_t maxRespLen,
  size_t& outRespLen
) {
  outRespLen = 0;
  uint8_t frame[MBEDO_MODBUS_BUF_SIZE];
  if (!reqPdu || reqLen == 0 || reqLen + 3 > sizeof(frame)) return false;

  frame[0] = slaveId;
  memcpy(&frame[1], reqPdu, reqLen);
  uint16_t crc = computeCrc16(frame, reqLen + 1);
  frame[reqLen + 1] = static_cast<uint8_t>(crc & 0xFF);
  frame[reqLen + 2] = static_cast<uint8_t>((crc >> 8) & 0xFF);

  while (_serial.available()) {
    _serial.read();
  }

  setTransmitMode(true);
  _serial.write(frame, reqLen + 3);
  _serial.flush();
  setTransmitMode(false);

  if (slaveId == 0) {
    return true;
  }

  uint8_t rx[MBEDO_MODBUS_BUF_SIZE];
  size_t rxLen = 0;
  unsigned long start = millis();
  unsigned long lastByteMs = start;

  while (millis() - start < _timeoutMs) {
    while (_serial.available() && rxLen < sizeof(rx)) {
      rx[rxLen++] = static_cast<uint8_t>(_serial.read());
      lastByteMs = millis();
    }
    if (rxLen >= 5 && millis() - lastByteMs >= 10) {
      break;
    }
    delay(1);
  }

  if (rxLen < 5 || rx[0] != slaveId) {
    return false;
  }

  uint16_t expectedCrc = computeCrc16(rx, rxLen - 2);
  uint16_t gotCrc = static_cast<uint16_t>(rx[rxLen - 2]) |
                    (static_cast<uint16_t>(rx[rxLen - 1]) << 8);
  if (expectedCrc != gotCrc) {
    return false;
  }

  size_t pduLen = rxLen - 3;
  if (pduLen > maxRespLen) {
    return false;
  }
  memcpy(respPdu, &rx[1], pduLen);
  outRespLen = pduLen;
  return true;
}

inline MbedoModbusTCP::MbedoModbusTCP(const char* host, uint16_t port)
  : _host(host ? host : ""), _port(port), _transactionId(1), _customTcp(nullptr) {
  _timeoutMs = 1000;
}

inline MbedoModbusTCP::MbedoModbusTCP(IPAddress ip, uint16_t port)
  : _host(ip.toString()), _port(port), _transactionId(1), _customTcp(nullptr) {
  _timeoutMs = 1000;
}

inline bool MbedoModbusTCP::begin(MbedoConnect& client) {
  return MbedoModbusBase::begin(client);
}

inline void MbedoModbusTCP::setEndpoint(const char* host, uint16_t port) {
  _host = host ? host : "";
  _port = port;
  disconnect();
}

inline void MbedoModbusTCP::setClient(Client& tcpClient) {
  _customTcp = &tcpClient;
}

inline Client* MbedoModbusTCP::activeClient() {
  if (_customTcp) return _customTcp;
#if MBEDO_HAS_WIFI
  return &_tcp;
#else
  return nullptr;
#endif
}

inline void MbedoModbusTCP::disconnect() {
  Client* c = activeClient();
  if (c) c->stop();
}

inline bool MbedoModbusTCP::ensureConnected() {
  if (_host.length() == 0) return false;
  Client* c = activeClient();
  if (!c) return false;
  if (c->connected()) return true;
  if (!_customTcp && !mbedoCheckDefaultLinkReady()) {
    return false;
  }

  c->setTimeout(_timeoutMs);
  return c->connect(_host.c_str(), _port);
}

inline bool MbedoModbusTCP::readExact(uint8_t* dst, size_t len) {
  Client* c = activeClient();
  if (!c) return false;
  size_t got = 0;
  unsigned long start = millis();
  while (got < len && millis() - start < _timeoutMs) {
    int avail = c->available();
    if (avail > 0) {
      int n = c->read(dst + got, len - got);
      if (n > 0) {
        got += static_cast<size_t>(n);
        continue;
      }
    }
    if (!c->connected()) break;
    delay(1);
  }
  return got == len;
}

inline bool MbedoModbusTCP::transactPdu(
  uint8_t slaveId,
  const uint8_t* reqPdu,
  size_t reqLen,
  uint8_t* respPdu,
  size_t maxRespLen,
  size_t& outRespLen
) {
  outRespLen = 0;
  uint8_t frame[MBEDO_MODBUS_BUF_SIZE];
  if (!reqPdu || reqLen == 0 || 7 + reqLen > sizeof(frame)) return false;
  Client* c = activeClient();
  if (!c) return false;

  for (uint8_t attempt = 0; attempt < 2; attempt++) {
    if (!ensureConnected()) {
      return false;
    }

    while (c->available()) {
      c->read();
    }

    uint16_t txId = _transactionId++;
    mbedo_modbus_detail::writeU16BE(&frame[0], txId);
    mbedo_modbus_detail::writeU16BE(&frame[2], 0x0000);
    mbedo_modbus_detail::writeU16BE(&frame[4], static_cast<uint16_t>(reqLen + 1));
    frame[6] = slaveId;
    memcpy(&frame[7], reqPdu, reqLen);

    size_t totalLen = 7 + reqLen;
    if (c->write(frame, totalLen) != totalLen) {
      disconnect();
      continue;
    }

    uint8_t mbap[7];
    if (!readExact(mbap, sizeof(mbap))) {
      disconnect();
      continue;
    }

    uint16_t rxTxId = mbedo_modbus_detail::readU16BE(&mbap[0]);
    uint16_t rxProto = mbedo_modbus_detail::readU16BE(&mbap[2]);
    uint16_t rxLength = mbedo_modbus_detail::readU16BE(&mbap[4]);
    uint8_t rxUnit = mbap[6];

    if (rxTxId != txId || rxProto != 0 || rxLength < 2 || rxUnit != slaveId) {
      disconnect();
      return false;
    }

    size_t pduLen = static_cast<size_t>(rxLength - 1);
    if (pduLen > maxRespLen) {
      disconnect();
      return false;
    }

    if (!readExact(respPdu, pduLen)) {
      disconnect();
      continue;
    }

    outRespLen = pduLen;
    return true;
  }

  return false;
}
