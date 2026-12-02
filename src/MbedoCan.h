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

/**
 * Zero-dependency CAN / TWAI industrial & automotive bus adapter.
 * Uses native TWAI on ESP32 and native R7FA4M1 CAN on Arduino UNO R4 WiFi.
 */
class MbedoCanAdapter : public IMbedoProtocolAdapter {
public:
  explicit MbedoCanAdapter(uint32_t bitrate = 500000);
  MbedoCanAdapter(int8_t txPin, int8_t rxPin, uint32_t bitrate = 500000);

  const char* name() const override { return "can"; }
  bool begin(MbedoConnect& client) override;
  void loop(MbedoConnect& client) override;
  void collectTelemetry(MbedoConnect& client) override;
  bool handleCommand(const char* key, JsonVariantConst value) override;

  bool mapSignalU8(uint32_t canId, uint8_t startByte, const char* telemetryKey, float scale = 1.0f, float offset = 0.0f, bool extendedId = false);
  bool mapSignalU16(uint32_t canId, uint8_t startByte, const char* telemetryKey, bool bigEndian = true, float scale = 1.0f, float offset = 0.0f, bool extendedId = false);
  bool mapSignalS16(uint32_t canId, uint8_t startByte, const char* telemetryKey, bool bigEndian = true, float scale = 1.0f, float offset = 0.0f, bool extendedId = false);
  bool mapSignalU32(uint32_t canId, uint8_t startByte, const char* telemetryKey, bool bigEndian = true, float scale = 1.0f, float offset = 0.0f, bool extendedId = false);
  bool mapSignalFloat(uint32_t canId, uint8_t startByte, const char* telemetryKey, bool bigEndian = true, float scale = 1.0f, float offset = 0.0f, bool extendedId = false);

  bool bindCommandBool(const char* commandKey, uint32_t canId, uint8_t startByte = 0, uint8_t dlc = 8, bool extendedId = false);
  bool bindCommandU8(const char* commandKey, uint32_t canId, uint8_t startByte = 0, float scale = 1.0f, uint8_t dlc = 8, bool extendedId = false);
  bool bindCommandU16(const char* commandKey, uint32_t canId, uint8_t startByte = 0, bool bigEndian = true, float scale = 1.0f, uint8_t dlc = 8, bool extendedId = false);

  bool sendFrame(uint32_t canId, const uint8_t* data, uint8_t dlc, bool extendedId = false);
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

  bool addSignal(
    uint32_t canId,
    bool extendedId,
    uint8_t startByte,
    MbedoCanSignalType type,
    bool bigEndian,
    const char* key,
    float scale,
    float offset
  );
  void decodeFrame(uint32_t canId, bool extendedId, const uint8_t* data, uint8_t dlc);
};

#endif
