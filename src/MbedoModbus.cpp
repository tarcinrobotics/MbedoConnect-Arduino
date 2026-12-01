#include "MbedoModbus.h"

namespace {
uint16_t wordCountForType(MbedoModbusDataType type) {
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

uint16_t readU16BE(const uint8_t* p) {
  return (static_cast<uint16_t>(p[0]) << 8) | static_cast<uint16_t>(p[1]);
}

void writeU16BE(uint8_t* p, uint16_t v) {
  p[0] = static_cast<uint8_t>((v >> 8) & 0xFF);
  p[1] = static_cast<uint8_t>(v & 0xFF);
}
}  // namespace

MbedoModbusBase::MbedoModbusBase()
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

bool MbedoModbusBase::begin(MbedoConnect& client) {
  (void)client;
  _lastScanStartMs = 0;
  _scanIndex = 0;
  _scanActive = (_readCount > 0);
  return true;
}

void MbedoModbusBase::setPollInterval(unsigned long intervalMs) {
  _pollIntervalMs = intervalMs;
}

void MbedoModbusBase::setInterFrameDelay(uint16_t delayMs) {
  _interFrameMs = delayMs;
}

void MbedoModbusBase::setResponseTimeout(uint16_t timeoutMs) {
  _timeoutMs = timeoutMs >= 50 ? timeoutMs : 50;
}

bool MbedoModbusBase::addReadBinding(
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

bool MbedoModbusBase::mapCoil(uint8_t slaveId, uint16_t addr, const char* telemetryKey) {
  return addReadBinding(slaveId, 0x01, addr, MBEDO_MB_BOOL, telemetryKey, 1.0f, 0.0f);
}

bool MbedoModbusBase::mapDiscreteInput(uint8_t slaveId, uint16_t addr, const char* telemetryKey) {
  return addReadBinding(slaveId, 0x02, addr, MBEDO_MB_BOOL, telemetryKey, 1.0f, 0.0f);
}

bool MbedoModbusBase::mapHoldingU16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale, float offset) {
  return addReadBinding(slaveId, 0x03, addr, MBEDO_MB_UINT16, telemetryKey, scale, offset);
}

bool MbedoModbusBase::mapHoldingS16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale, float offset) {
  return addReadBinding(slaveId, 0x03, addr, MBEDO_MB_INT16, telemetryKey, scale, offset);
}

bool MbedoModbusBase::mapInputU16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale, float offset) {
  return addReadBinding(slaveId, 0x04, addr, MBEDO_MB_UINT16, telemetryKey, scale, offset);
}

bool MbedoModbusBase::mapInputS16(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale, float offset) {
  return addReadBinding(slaveId, 0x04, addr, MBEDO_MB_INT16, telemetryKey, scale, offset);
}

bool MbedoModbusBase::mapHoldingU32(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale, float offset) {
  return addReadBinding(slaveId, 0x03, addr, MBEDO_MB_UINT32_BE, telemetryKey, scale, offset);
}

bool MbedoModbusBase::mapInputU32(uint8_t slaveId, uint16_t addr, const char* telemetryKey, float scale, float offset) {
  return addReadBinding(slaveId, 0x04, addr, MBEDO_MB_UINT32_BE, telemetryKey, scale, offset);
}

bool MbedoModbusBase::mapHoldingFloat(uint8_t slaveId, uint16_t addr, const char* telemetryKey, bool swapWords, float scale, float offset) {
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

bool MbedoModbusBase::mapInputFloat(uint8_t slaveId, uint16_t addr, const char* telemetryKey, bool swapWords, float scale, float offset) {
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

bool MbedoModbusBase::bindCoilCommand(uint8_t slaveId, uint16_t addr, const char* commandKey) {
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

bool MbedoModbusBase::bindRegisterCommand(uint8_t slaveId, uint16_t addr, const char* commandKey, float scale, bool isSigned) {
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

bool MbedoModbusBase::readCachedPoint(uint8_t index, float& outValue) const {
  if (index >= _readCount || !_reads[index].valid) return false;
  outValue = _reads[index].dataType == MBEDO_MB_BOOL
    ? (_reads[index].boolVal ? 1.0f : 0.0f)
    : _reads[index].numVal;
  return true;
}

void MbedoModbusBase::loop(MbedoConnect& client) {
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

void MbedoModbusBase::collectTelemetry(MbedoConnect& client) {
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

bool MbedoModbusBase::handleCommand(const char* key, JsonVariantConst value) {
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

bool MbedoModbusBase::pollSinglePoint(ReadBinding& b) {
  uint16_t count = wordCountForType(b.dataType);
  uint8_t req[5];
  req[0] = b.functionCode;
  writeU16BE(&req[1], b.address);
  writeU16BE(&req[3], count);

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
      raw = static_cast<float>(readU16BE(payload));
      break;
    case MBEDO_MB_INT16:
      raw = static_cast<float>(static_cast<int16_t>(readU16BE(payload)));
      break;
    case MBEDO_MB_UINT32_BE: {
      uint32_t u32 = (static_cast<uint32_t>(readU16BE(payload)) << 16) |
                     static_cast<uint32_t>(readU16BE(payload + 2));
      raw = static_cast<float>(u32);
      break;
    }
    case MBEDO_MB_INT32_BE: {
      uint32_t u32 = (static_cast<uint32_t>(readU16BE(payload)) << 16) |
                     static_cast<uint32_t>(readU16BE(payload + 2));
      raw = static_cast<float>(static_cast<int32_t>(u32));
      break;
    }
    case MBEDO_MB_FLOAT32_BE:
    case MBEDO_MB_FLOAT32_LE_WORDS: {
      uint16_t w0 = readU16BE(payload);
      uint16_t w1 = readU16BE(payload + 2);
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

bool MbedoModbusBase::writeCoil(uint8_t slaveId, uint16_t addr, bool on) {
  uint8_t req[5];
  req[0] = 0x05;
  writeU16BE(&req[1], addr);
  writeU16BE(&req[3], on ? 0xFF00 : 0x0000);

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

bool MbedoModbusBase::writeRegister(uint8_t slaveId, uint16_t addr, uint16_t value) {
  uint8_t req[5];
  req[0] = 0x06;
  writeU16BE(&req[1], addr);
  writeU16BE(&req[3], value);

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

bool MbedoModbusBase::writeMultipleCoils(uint8_t slaveId, uint16_t addr, uint16_t count, const uint8_t* packedBits) {
  if (!packedBits || count == 0 || count > 256) return false;
  uint8_t byteCount = static_cast<uint8_t>((count + 7) / 8);
  uint8_t req[40];
  if (static_cast<size_t>(6 + byteCount) > sizeof(req)) return false;

  req[0] = 0x0F;
  writeU16BE(&req[1], addr);
  writeU16BE(&req[3], count);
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

bool MbedoModbusBase::writeMultipleRegisters(uint8_t slaveId, uint16_t addr, uint16_t count, const uint16_t* values) {
  if (!values || count == 0 || count > 32) return false;
  uint8_t byteCount = static_cast<uint8_t>(count * 2);
  uint8_t req[72];
  if (static_cast<size_t>(6 + byteCount) > sizeof(req)) return false;

  req[0] = 0x10;
  writeU16BE(&req[1], addr);
  writeU16BE(&req[3], count);
  req[5] = byteCount;
  for (uint16_t i = 0; i < count; i++) {
    writeU16BE(&req[6 + i * 2], values[i]);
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

bool MbedoModbusBase::readRegisters(uint8_t slaveId, uint8_t functionCode, uint16_t addr, uint16_t count, uint16_t* outRegs) {
  if (!outRegs || count == 0 || count > 32) return false;
  uint8_t req[5];
  req[0] = functionCode;
  writeU16BE(&req[1], addr);
  writeU16BE(&req[3], count);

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
    outRegs[i] = readU16BE(&resp[2 + i * 2]);
  }
  return true;
}

// ---------------------------------------------------------------------------
// MbedoModbusRTU
// ---------------------------------------------------------------------------

MbedoModbusRTU::MbedoModbusRTU(Stream& serial, int8_t deRePin)
  : _serial(serial), _deRePin(deRePin), _turnaroundUs(100) {
  _timeoutMs = 300;
}

bool MbedoModbusRTU::begin(MbedoConnect& client) {
  if (_deRePin >= 0) {
    pinMode(_deRePin, OUTPUT);
    digitalWrite(_deRePin, LOW);
  }
  return MbedoModbusBase::begin(client);
}

void MbedoModbusRTU::setTurnaroundDelayUs(uint16_t delayUs) {
  _turnaroundUs = delayUs;
}

void MbedoModbusRTU::setTransmitMode(bool tx) {
  if (_deRePin >= 0) {
    digitalWrite(_deRePin, tx ? HIGH : LOW);
    if (_turnaroundUs > 0) {
      delayMicroseconds(_turnaroundUs);
    }
  }
}

uint16_t MbedoModbusRTU::computeCrc16(const uint8_t* data, size_t len) {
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

bool MbedoModbusRTU::transactPdu(
  uint8_t slaveId,
  const uint8_t* reqPdu,
  size_t reqLen,
  uint8_t* respPdu,
  size_t maxRespLen,
  size_t& outRespLen
) {
  outRespLen = 0;
  if (!reqPdu || reqLen == 0 || reqLen + 3 > 256) return false;

  uint8_t frame[256];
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

  // Broadcast frames (slaveId == 0) receive no response
  if (slaveId == 0) {
    return true;
  }

  uint8_t rx[256];
  size_t rxLen = 0;
  unsigned long start = millis();
  unsigned long lastByteMs = start;

  while (millis() - start < _timeoutMs) {
    while (_serial.available() && rxLen < sizeof(rx)) {
      rx[rxLen++] = static_cast<uint8_t>(_serial.read());
      lastByteMs = millis();
    }
    // 10ms inter-character silence marks RTU frame completion cleanly across common baud rates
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

// ---------------------------------------------------------------------------
// MbedoModbusTCP
// ---------------------------------------------------------------------------

MbedoModbusTCP::MbedoModbusTCP(const char* host, uint16_t port)
  : _host(host ? host : ""), _port(port), _transactionId(1) {
  _timeoutMs = 1000;
}

MbedoModbusTCP::MbedoModbusTCP(IPAddress ip, uint16_t port)
  : _host(ip.toString()), _port(port), _transactionId(1) {
  _timeoutMs = 1000;
}

bool MbedoModbusTCP::begin(MbedoConnect& client) {
  return MbedoModbusBase::begin(client);
}

void MbedoModbusTCP::setEndpoint(const char* host, uint16_t port) {
  _host = host ? host : "";
  _port = port;
  disconnect();
}

void MbedoModbusTCP::disconnect() {
  _tcp.stop();
}

bool MbedoModbusTCP::ensureConnected() {
  if (_host.length() == 0) return false;
  if (_tcp.connected()) return true;
  if (WiFi.status() != WL_CONNECTED) return false;

  _tcp.setTimeout(_timeoutMs);
  return _tcp.connect(_host.c_str(), _port);
}

bool MbedoModbusTCP::readExact(uint8_t* dst, size_t len) {
  size_t got = 0;
  unsigned long start = millis();
  while (got < len && millis() - start < _timeoutMs) {
    int avail = _tcp.available();
    if (avail > 0) {
      int n = _tcp.read(dst + got, len - got);
      if (n > 0) {
        got += static_cast<size_t>(n);
        continue;
      }
    }
    if (!_tcp.connected()) break;
    delay(1);
  }
  return got == len;
}

bool MbedoModbusTCP::transactPdu(
  uint8_t slaveId,
  const uint8_t* reqPdu,
  size_t reqLen,
  uint8_t* respPdu,
  size_t maxRespLen,
  size_t& outRespLen
) {
  outRespLen = 0;
  if (!reqPdu || reqLen == 0 || reqLen > 253) return false;

  for (uint8_t attempt = 0; attempt < 2; attempt++) {
    if (!ensureConnected()) {
      return false;
    }

    while (_tcp.available()) {
      _tcp.read();
    }

    uint16_t txId = _transactionId++;
    uint8_t frame[260];
    writeU16BE(&frame[0], txId);
    writeU16BE(&frame[2], 0x0000);  // Modbus Protocol ID
    writeU16BE(&frame[4], static_cast<uint16_t>(reqLen + 1));
    frame[6] = slaveId;
    memcpy(&frame[7], reqPdu, reqLen);

    size_t totalLen = 7 + reqLen;
    if (_tcp.write(frame, totalLen) != totalLen) {
      disconnect();
      continue;
    }

    uint8_t mbap[7];
    if (!readExact(mbap, sizeof(mbap))) {
      disconnect();
      continue;
    }

    uint16_t rxTxId = readU16BE(&mbap[0]);
    uint16_t rxProto = readU16BE(&mbap[2]);
    uint16_t rxLength = readU16BE(&mbap[4]);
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
