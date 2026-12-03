#pragma once

#include <Arduino.h>
#include "MbedoConfig.h"
#include "MbedoConnect.h"
#include "MbedoAdapter.h"

#if defined(ESP32) || defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_UNOWIFIR4) || defined(ARDUINO_ARCH_RENESAS)

#if defined(ESP32)
  #ifndef CONFIG_TWAI_SUPPRESS_DEPRECATE_WARN
    #define CONFIG_TWAI_SUPPRESS_DEPRECATE_WARN 1
  #endif
  #include <driver/twai.h>
#else
  #include <Arduino_CAN.h>
#endif

enum MbedoCanSignalType : uint8_t {
  MBEDO_CAN_U8 = 0,
  MBEDO_CAN_U16,
  MBEDO_CAN_S16,
  MBEDO_CAN_U32,
  MBEDO_CAN_FLOAT32
};

enum MbedoCanCmdType : uint8_t {
  MBEDO_CAN_CMD_BOOL = 0,
  MBEDO_CAN_CMD_U8,
  MBEDO_CAN_CMD_U16
};

namespace mbedo_can_detail {
static inline uint8_t widthForSignal(MbedoCanSignalType type) {
  switch (type) {
    case MBEDO_CAN_U8: return 1;
    case MBEDO_CAN_U16:
    case MBEDO_CAN_S16: return 2;
    case MBEDO_CAN_U32:
    case MBEDO_CAN_FLOAT32: return 4;
    default: return 1;
  }
}

static inline uint16_t readU16Order(const uint8_t* p, bool bigEndian) {
  return bigEndian
    ? ((static_cast<uint16_t>(p[0]) << 8) | static_cast<uint16_t>(p[1]))
    : ((static_cast<uint16_t>(p[1]) << 8) | static_cast<uint16_t>(p[0]));
}

static inline uint32_t readU32Order(const uint8_t* p, bool bigEndian) {
  return bigEndian
    ? ((static_cast<uint32_t>(p[0]) << 24) |
       (static_cast<uint32_t>(p[1]) << 16) |
       (static_cast<uint32_t>(p[2]) << 8) |
       static_cast<uint32_t>(p[3]))
    : ((static_cast<uint32_t>(p[3]) << 24) |
       (static_cast<uint32_t>(p[2]) << 16) |
       (static_cast<uint32_t>(p[1]) << 8) |
       static_cast<uint32_t>(p[0]));
}
}  // namespace mbedo_can_detail

/**
 * Header-only zero-dependency CAN / TWAI industrial & automotive bus adapter.
 * Uses native TWAI on ESP32 and native R7FA4M1 CAN on Arduino UNO R4 WiFi.
 */
class MbedoCanAdapter : public IMbedoProtocolAdapter {
public:
  inline explicit MbedoCanAdapter(uint32_t bitrate = 500000);
  inline MbedoCanAdapter(int8_t txPin, int8_t rxPin, uint32_t bitrate = 500000);

  const char* name() const override { return "can"; }
  inline bool begin(MbedoConnect& client) override;
  inline void loop(MbedoConnect& client) override;
  inline void collectTelemetry(MbedoConnect& client) override;
  inline bool handleCommand(const char* key, JsonVariantConst value) override;

  inline bool mapSignalU8(uint32_t canId, uint8_t startByte, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f, bool extendedId = false);
  inline bool mapSignalU16(uint32_t canId, uint8_t startByte, const char* telemetryKey, bool bigEndian = true, float scale = 1.0f, float offset = 0.0f, bool extendedId = false);
  inline bool mapSignalS16(uint32_t canId, uint8_t startByte, const char* telemetryKey, bool bigEndian = true, float scale = 1.0f, float offset = 0.0f, bool extendedId = false);
  inline bool mapSignalU32(uint32_t canId, uint8_t startByte, const char* telemetryKey, bool bigEndian = true, float scale = 1.0f, float offset = 0.0f, bool extendedId = false);
  inline bool mapSignalFloat(uint32_t canId, uint8_t startByte, const char* telemetryKey, bool bigEndian = true, float scale = 1.0f, float offset = 0.0f, bool extendedId = false);

  inline bool bindCommandBool(const char* commandKey, uint32_t canId, uint8_t startByte = 0, uint8_t dlc = 8, bool extendedId = false);
  inline bool bindCommandU8(const char* commandKey, uint32_t canId, uint8_t startByte = 0, float scale = 1.0f, uint8_t dlc = 8, bool extendedId = false);
  inline bool bindCommandU16(const char* commandKey, uint32_t canId, uint8_t startByte = 0, bool bigEndian = true, float scale = 1.0f, uint8_t dlc = 8, bool extendedId = false);

  inline bool sendFrame(uint32_t canId, const uint8_t* data, uint8_t dlc, bool extendedId = false);
  uint32_t getRxFrameCount() const { return _rxFrames; }

private:
  struct SignalBinding {
    uint32_t canId;
    bool extendedId;
    uint8_t startByte;
    MbedoCanSignalType type;
    bool bigEndian;
    float scale;
    float offset;
    String key;
    bool valid;
    float value;
  };

  struct CommandBinding {
    String key;
    uint32_t canId;
    bool extendedId;
    uint8_t startByte;
    uint8_t dlc;
    MbedoCanCmdType type;
    bool bigEndian;
    float scale;
  };

  int8_t _txPin;
  int8_t _rxPin;
  uint32_t _bitrate;
  bool _started;
  uint32_t _rxFrames;

  SignalBinding _signals[MBEDO_CAN_MAX_SIGNALS];
  uint8_t _signalCount;
  CommandBinding _commands[MBEDO_CAN_MAX_COMMANDS];
  uint8_t _commandCount;

  inline bool addSignal(
    uint32_t canId,
    bool extendedId,
    uint8_t startByte,
    MbedoCanSignalType type,
    bool bigEndian,
    const char* key,
    float scale,
    float offset
  );
  inline void decodeFrame(uint32_t canId, bool extendedId, const uint8_t* data, uint8_t dlc);
};

inline MbedoCanAdapter::MbedoCanAdapter(uint32_t bitrate)
  : _txPin(5),
    _rxPin(4),
    _bitrate(bitrate),
    _started(false),
    _rxFrames(0),
    _signalCount(0),
    _commandCount(0) {}

inline MbedoCanAdapter::MbedoCanAdapter(int8_t txPin, int8_t rxPin, uint32_t bitrate)
  : _txPin(txPin),
    _rxPin(rxPin),
    _bitrate(bitrate),
    _started(false),
    _rxFrames(0),
    _signalCount(0),
    _commandCount(0) {}

inline bool MbedoCanAdapter::begin(MbedoConnect& client) {
  (void)client;
  if (_started) return true;

#if defined(ESP32)
  twai_general_config_t gCfg = TWAI_GENERAL_CONFIG_DEFAULT(
    static_cast<gpio_num_t>(_txPin),
    static_cast<gpio_num_t>(_rxPin),
    TWAI_MODE_NORMAL
  );
  twai_timing_config_t tCfg = TWAI_TIMING_CONFIG_500KBITS();
  if (_bitrate == 125000) {
    tCfg = TWAI_TIMING_CONFIG_125KBITS();
  } else if (_bitrate == 250000) {
    tCfg = TWAI_TIMING_CONFIG_250KBITS();
  } else if (_bitrate == 1000000) {
    tCfg = TWAI_TIMING_CONFIG_1MBITS();
  }
  twai_filter_config_t fCfg = TWAI_FILTER_CONFIG_ACCEPT_ALL();

  if (twai_driver_install(&gCfg, &tCfg, &fCfg) != ESP_OK) {
    Serial.println(F("[MbedoCan] TWAI driver install failed."));
    return false;
  }
  if (twai_start() != ESP_OK) {
    Serial.println(F("[MbedoCan] TWAI start failed."));
    return false;
  }
  _started = true;
#else
  CanBitRate br = CanBitRate::BR_500k;
  if (_bitrate == 125000) {
    br = CanBitRate::BR_125k;
  } else if (_bitrate == 250000) {
    br = CanBitRate::BR_250k;
  } else if (_bitrate == 1000000) {
    br = CanBitRate::BR_1000k;
  }
  _started = CAN.begin(br);
  if (!_started) {
    Serial.println(F("[MbedoCan] CAN.begin failed."));
  }
#endif
  return _started;
}

inline bool MbedoCanAdapter::addSignal(
  uint32_t canId,
  bool extendedId,
  uint8_t startByte,
  MbedoCanSignalType type,
  bool bigEndian,
  const char* key,
  float scale,
  float offset
) {
  if (!key || strlen(key) == 0 || _signalCount >= MBEDO_CAN_MAX_SIGNALS) return false;
  if (startByte + mbedo_can_detail::widthForSignal(type) > 8) return false;

  SignalBinding& s = _signals[_signalCount++];
  s.canId = canId;
  s.extendedId = extendedId;
  s.startByte = startByte;
  s.type = type;
  s.bigEndian = bigEndian;
  s.scale = scale;
  s.offset = offset;
  s.key = key;
  s.valid = false;
  s.value = 0.0f;
  return true;
}

inline bool MbedoCanAdapter::mapSignalU8(uint32_t canId, uint8_t startByte, const char* telemetryKey, float scale, float offset, bool extendedId) {
  return addSignal(canId, extendedId, startByte, MBEDO_CAN_U8, true, telemetryKey, scale, offset);
}

inline bool MbedoCanAdapter::mapSignalU16(uint32_t canId, uint8_t startByte, const char* telemetryKey, bool bigEndian, float scale, float offset, bool extendedId) {
  return addSignal(canId, extendedId, startByte, MBEDO_CAN_U16, bigEndian, telemetryKey, scale, offset);
}

inline bool MbedoCanAdapter::mapSignalS16(uint32_t canId, uint8_t startByte, const char* telemetryKey, bool bigEndian, float scale, float offset, bool extendedId) {
  return addSignal(canId, extendedId, startByte, MBEDO_CAN_S16, bigEndian, telemetryKey, scale, offset);
}

inline bool MbedoCanAdapter::mapSignalU32(uint32_t canId, uint8_t startByte, const char* telemetryKey, bool bigEndian, float scale, float offset, bool extendedId) {
  return addSignal(canId, extendedId, startByte, MBEDO_CAN_U32, bigEndian, telemetryKey, scale, offset);
}

inline bool MbedoCanAdapter::mapSignalFloat(uint32_t canId, uint8_t startByte, const char* telemetryKey, bool bigEndian, float scale, float offset, bool extendedId) {
  return addSignal(canId, extendedId, startByte, MBEDO_CAN_FLOAT32, bigEndian, telemetryKey, scale, offset);
}

inline bool MbedoCanAdapter::bindCommandBool(const char* commandKey, uint32_t canId, uint8_t startByte, uint8_t dlc, bool extendedId) {
  if (!commandKey || strlen(commandKey) == 0 || startByte >= 8 || _commandCount >= MBEDO_CAN_MAX_COMMANDS) {
    return false;
  }
  CommandBinding& c = _commands[_commandCount++];
  c.key = commandKey;
  c.canId = canId;
  c.extendedId = extendedId;
  c.startByte = startByte;
  c.dlc = (dlc >= 1 && dlc <= 8) ? dlc : 8;
  c.type = MBEDO_CAN_CMD_BOOL;
  c.bigEndian = true;
  c.scale = 1.0f;
  return true;
}

inline bool MbedoCanAdapter::bindCommandU8(const char* commandKey, uint32_t canId, uint8_t startByte, float scale, uint8_t dlc, bool extendedId) {
  if (!commandKey || strlen(commandKey) == 0 || startByte >= 8 || _commandCount >= MBEDO_CAN_MAX_COMMANDS) {
    return false;
  }
  CommandBinding& c = _commands[_commandCount++];
  c.key = commandKey;
  c.canId = canId;
  c.extendedId = extendedId;
  c.startByte = startByte;
  c.dlc = (dlc >= 1 && dlc <= 8) ? dlc : 8;
  c.type = MBEDO_CAN_CMD_U8;
  c.bigEndian = true;
  c.scale = (scale != 0.0f) ? scale : 1.0f;
  return true;
}

inline bool MbedoCanAdapter::bindCommandU16(const char* commandKey, uint32_t canId, uint8_t startByte, bool bigEndian, float scale, uint8_t dlc, bool extendedId) {
  if (!commandKey || strlen(commandKey) == 0 || startByte + 2 > 8 || _commandCount >= MBEDO_CAN_MAX_COMMANDS) {
    return false;
  }
  CommandBinding& c = _commands[_commandCount++];
  c.key = commandKey;
  c.canId = canId;
  c.extendedId = extendedId;
  c.startByte = startByte;
  c.dlc = (dlc >= 2 && dlc <= 8) ? dlc : 8;
  c.type = MBEDO_CAN_CMD_U16;
  c.bigEndian = bigEndian;
  c.scale = (scale != 0.0f) ? scale : 1.0f;
  return true;
}

inline void MbedoCanAdapter::decodeFrame(uint32_t canId, bool extendedId, const uint8_t* data, uint8_t dlc) {
  _rxFrames++;
  for (uint8_t i = 0; i < _signalCount; i++) {
    SignalBinding& s = _signals[i];
    if (s.canId != canId || s.extendedId != extendedId) continue;
    uint8_t width = mbedo_can_detail::widthForSignal(s.type);
    if (s.startByte + width > dlc) continue;

    const uint8_t* p = &data[s.startByte];
    float raw = 0.0f;
    switch (s.type) {
      case MBEDO_CAN_U8:
        raw = static_cast<float>(p[0]);
        break;
      case MBEDO_CAN_U16:
        raw = static_cast<float>(mbedo_can_detail::readU16Order(p, s.bigEndian));
        break;
      case MBEDO_CAN_S16:
        raw = static_cast<float>(static_cast<int16_t>(mbedo_can_detail::readU16Order(p, s.bigEndian)));
        break;
      case MBEDO_CAN_U32:
        raw = static_cast<float>(mbedo_can_detail::readU32Order(p, s.bigEndian));
        break;
      case MBEDO_CAN_FLOAT32: {
        uint32_t bits = mbedo_can_detail::readU32Order(p, s.bigEndian);
        memcpy(&raw, &bits, sizeof(raw));
        break;
      }
      default:
        continue;
    }

    s.value = raw * s.scale + s.offset;
    s.valid = true;
  }
}

inline void MbedoCanAdapter::loop(MbedoConnect& client) {
  (void)client;
  if (!_started) return;

#if defined(ESP32)
  twai_message_t msg;
  while (twai_receive(&msg, 0) == ESP_OK) {
    if (!msg.rtr) {
      decodeFrame(msg.identifier, msg.extd != 0, msg.data, msg.data_length_code);
    }
  }
#else
  while (CAN.available()) {
    CanMsg msg = CAN.read();
    bool ext = msg.isExtendedId();
    uint32_t id = ext ? msg.getExtendedId() : msg.getStandardId();
    decodeFrame(id, ext, msg.data, msg.data_length);
  }
#endif
}

inline void MbedoCanAdapter::collectTelemetry(MbedoConnect& client) {
  for (uint8_t i = 0; i < _signalCount; i++) {
    if (_signals[i].valid) {
      client.set(_signals[i].key.c_str(), _signals[i].value);
    }
  }
}

inline bool MbedoCanAdapter::sendFrame(uint32_t canId, const uint8_t* data, uint8_t dlc, bool extendedId) {
  if (!_started || dlc > 8 || (dlc > 0 && !data)) return false;

#if defined(ESP32)
  twai_message_t msg{};
  msg.identifier = canId;
  msg.extd = extendedId ? 1 : 0;
  msg.data_length_code = dlc;
  if (dlc > 0) {
    memcpy(msg.data, data, dlc);
  }
  return twai_transmit(&msg, pdMS_TO_TICKS(10)) == ESP_OK;
#else
  CanMsg msg(extendedId ? CanExtendedId(canId) : CanStandardId(canId), dlc, data);
  return CAN.write(msg) >= 0;
#endif
}

inline bool MbedoCanAdapter::handleCommand(const char* key, JsonVariantConst value) {
  if (!key || !_started) return false;
  bool matched = false;

  for (uint8_t i = 0; i < _commandCount; i++) {
    const CommandBinding& c = _commands[i];
    if (c.key != key) continue;
    matched = true;

    uint8_t buf[8] = {0};
    if (c.type == MBEDO_CAN_CMD_BOOL) {
      buf[c.startByte] = MbedoConnect::isOn(value) ? 1 : 0;
    } else {
      float scaled = value.as<float>() / c.scale;
      long rounded = static_cast<long>(scaled >= 0.0f ? (scaled + 0.5f) : (scaled - 0.5f));
      if (c.type == MBEDO_CAN_CMD_U8) {
        if (rounded < 0L) rounded = 0L;
        if (rounded > 255L) rounded = 255L;
        buf[c.startByte] = static_cast<uint8_t>(rounded);
      } else {
        if (rounded < 0L) rounded = 0L;
        if (rounded > 65535L) rounded = 65535L;
        uint16_t u16 = static_cast<uint16_t>(rounded);
        if (c.bigEndian) {
          buf[c.startByte] = static_cast<uint8_t>((u16 >> 8) & 0xFF);
          buf[c.startByte + 1] = static_cast<uint8_t>(u16 & 0xFF);
        } else {
          buf[c.startByte] = static_cast<uint8_t>(u16 & 0xFF);
          buf[c.startByte + 1] = static_cast<uint8_t>((u16 >> 8) & 0xFF);
        }
      }
    }

    sendFrame(c.canId, buf, c.dlc, c.extendedId);
  }
  return matched;
}

#endif
