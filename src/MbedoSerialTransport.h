#pragma once

#include "MbedoConfig.h"
#include "MbedoTransport.h"

/**
 * Header-only zero-dependency USB-C / UART Serial Bridge transport matching
 * mbedo-connect WebSerial bridge (WebSerialModal.tsx).
 *
 * Allows any board without Wi-Fi/Ethernet (Arduino Uno, Nano, Mega 2560,
 * UNO R4 Minima, Raspberry Pi Pico, VEGA ARIES v2/v3 USB mode) to publish
 * JSON telemetry lines and receive JSON downlink commands over Serial/UART.
 */
class MbedoSerialTransport : public IMbedoTransport {
public:
  inline explicit MbedoSerialTransport(Stream& port = Serial);

  const char* name() const override { return "serial"; }
  inline bool begin(const MbedoTransportConfig& config) override;
  inline void end() override;
  inline void loop() override;
  inline bool isReady() const override;
  bool supportsPush() const override { return true; }
  bool hasPendingPush() const override { return _rxCount > 0; }
  bool managesOwnLink() const override { return true; }

  inline bool sendTelemetry(
    const String& payload,
    int& outStatusCode,
    String& outResponseBody
  ) override;

  inline bool pollCommands(
    int& outStatusCode,
    String& outResponseBody
  ) override;

  inline void setPort(Stream& port);

private:
  Stream* _port;
  bool _configured;
  bool _rxOverflow;
  String _rxLine;

  String _rxQueue[MBEDO_PUSH_QUEUE_SIZE];
  uint8_t _rxHead;
  uint8_t _rxTail;
  uint8_t _rxCount;

  inline void enqueueMessage(const String& msg);
  inline bool dequeueMessage(String& outMsg);
};

inline MbedoSerialTransport::MbedoSerialTransport(Stream& port)
  : _port(&port),
    _configured(false),
    _rxOverflow(false),
    _rxHead(0),
    _rxTail(0),
    _rxCount(0) {
  _rxLine.reserve(160);
}

inline void MbedoSerialTransport::setPort(Stream& port) {
  _port = &port;
}

inline bool MbedoSerialTransport::begin(const MbedoTransportConfig& config) {
  (void)config;
  _configured = (_port != nullptr);
  return _configured;
}

inline void MbedoSerialTransport::end() {
  _rxLine = "";
  _rxOverflow = false;
}

inline bool MbedoSerialTransport::isReady() const {
  return _configured && _port != nullptr;
}

inline void MbedoSerialTransport::enqueueMessage(const String& msg) {
  if (_rxCount >= MBEDO_PUSH_QUEUE_SIZE) {
    _rxHead = (_rxHead + 1) % MBEDO_PUSH_QUEUE_SIZE;
    _rxCount--;
  }
  _rxQueue[_rxTail] = msg;
  _rxTail = (_rxTail + 1) % MBEDO_PUSH_QUEUE_SIZE;
  _rxCount++;
}

inline bool MbedoSerialTransport::dequeueMessage(String& outMsg) {
  if (_rxCount == 0) return false;
  outMsg = _rxQueue[_rxHead];
  _rxQueue[_rxHead] = "";
  _rxHead = (_rxHead + 1) % MBEDO_PUSH_QUEUE_SIZE;
  _rxCount--;
  return true;
}

inline void MbedoSerialTransport::loop() {
  if (!isReady()) return;

  while (_port->available() > 0) {
    int c = _port->read();
    if (c < 0) break;
    if (c == '\r') continue;
    if (c == '\n') {
      if (!_rxOverflow) {
        _rxLine.trim();
        if (_rxLine.startsWith(F("{")) && _rxLine.endsWith(F("}"))) {
          enqueueMessage(_rxLine);
        }
      }
      _rxLine = "";
      _rxOverflow = false;
      continue;
    }
    if (_rxOverflow) continue;
    if (_rxLine.length() < 384) {
      _rxLine += static_cast<char>(c);
    } else {
      _rxOverflow = true;
    }
  }
}

inline bool MbedoSerialTransport::sendTelemetry(
  const String& payload,
  int& outStatusCode,
  String& outResponseBody
) {
  outResponseBody = "";
  if (!isReady() || payload.length() == 0) {
    outStatusCode = 0;
    return false;
  }

  _port->println(payload);
  outStatusCode = 200;
  return true;
}

inline bool MbedoSerialTransport::pollCommands(
  int& outStatusCode,
  String& outResponseBody
) {
  outStatusCode = 204;
  outResponseBody = "";
  if (!isReady()) return false;

  if (dequeueMessage(outResponseBody)) {
    outStatusCode = 200;
  }
  return true;
}
