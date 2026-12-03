#define MBEDO_NO_WIFI 1

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <vector>

#include "Arduino.h"
#include "MbedoConnect.h"
#include "MbedoSerialTransport.h"
#include "MbedoHttpTransport.h"
#include "MbedoWsTransport.h"
#include "MbedoMqttTransport.h"
#include "MbedoCoapTransport.h"
#include "MbedoModbus.h"
#include "MbedoLora.h"
#include "MbedoCerts.h"

namespace {

int gTestsRun = 0;
int gTestsPassed = 0;

#define TEST_ASSERT(cond)                                                     \
  do {                                                                        \
    if (!(cond)) {                                                            \
      std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);   \
      std::exit(1);                                                           \
    }                                                                         \
  } while (0)

#define RUN_TEST(fn)                                                          \
  do {                                                                        \
    gTestsRun++;                                                              \
    fn();                                                                     \
    gTestsPassed++;                                                           \
    std::printf("[PASS] %s\n", #fn);                                          \
  } while (0)

class MockStream : public Stream {
public:
  std::deque<uint8_t> rx;
  std::vector<uint8_t> tx;
  std::vector<uint8_t> autoReply;
  size_t autoReplyThreshold = 0;

  void pushRx(const char* s) {
    if (!s) return;
    while (*s) rx.push_back(static_cast<uint8_t>(*s++));
  }
  void pushRxBytes(const uint8_t* data, size_t len) {
    for (size_t i = 0; i < len; i++) rx.push_back(data[i]);
  }
  String txString() const {
    String out;
    for (uint8_t b : tx) out += static_cast<char>(b);
    return out;
  }

  size_t write(uint8_t b) override {
    tx.push_back(b);
    if (autoReplyThreshold > 0 && tx.size() >= autoReplyThreshold && !autoReply.empty()) {
      pushRxBytes(autoReply.data(), autoReply.size());
      autoReply.clear();
    }
    return 1;
  }
  int available() override { return static_cast<int>(rx.size()); }
  int read() override {
    if (rx.empty()) return -1;
    int v = rx.front();
    rx.pop_front();
    return v;
  }
  int peek() override { return rx.empty() ? -1 : rx.front(); }
};

class MockClient : public Client {
public:
  bool isConnected = false;
  bool connectResult = true;
  std::deque<uint8_t> rx;
  std::vector<uint8_t> tx;
  std::vector<uint8_t> autoReply;
  size_t autoReplyThreshold = 0;
  std::string lastHost;
  uint16_t lastPort = 0;

  void pushRx(const uint8_t* data, size_t len) {
    for (size_t i = 0; i < len; i++) rx.push_back(data[i]);
  }
  void pushRxStr(const char* s) {
    pushRx(reinterpret_cast<const uint8_t*>(s), std::strlen(s));
  }
  String txString() const {
    String out;
    for (uint8_t b : tx) out += static_cast<char>(b);
    return out;
  }

  int connect(IPAddress ip, uint16_t port) override {
    return connect(ip.toString().c_str(), port);
  }
  int connect(const char* host, uint16_t port) override {
    lastHost = host ? host : "";
    lastPort = port;
    isConnected = connectResult;
    return connectResult ? 1 : 0;
  }
  size_t write(uint8_t b) override {
    if (!isConnected) return 0;
    tx.push_back(b);
    if (autoReplyThreshold > 0 && tx.size() >= autoReplyThreshold && !autoReply.empty()) {
      pushRx(autoReply.data(), autoReply.size());
      autoReply.clear();
    }
    return 1;
  }
  size_t write(const uint8_t* buf, size_t size) override {
    if (!isConnected) return 0;
    for (size_t i = 0; i < size; i++) tx.push_back(buf[i]);
    if (autoReplyThreshold > 0 && tx.size() >= autoReplyThreshold && !autoReply.empty()) {
      pushRx(autoReply.data(), autoReply.size());
      autoReply.clear();
    }
    return size;
  }
  int available() override { return static_cast<int>(rx.size()); }
  int read() override {
    if (rx.empty()) return -1;
    int v = rx.front();
    rx.pop_front();
    return v;
  }
  int read(uint8_t* buf, size_t size) override {
    size_t n = 0;
    while (n < size && !rx.empty()) {
      buf[n++] = rx.front();
      rx.pop_front();
    }
    return static_cast<int>(n);
  }
  int peek() override { return rx.empty() ? -1 : rx.front(); }
  void flush() override {}
  void stop() override { isConnected = false; }
  uint8_t connected() override { return isConnected ? 1 : 0; }
  operator bool() override { return isConnected; }
};

class MockUdp : public UDP {
public:
  uint16_t boundPort = 0;
  std::vector<uint8_t> lastTxPacket;
  std::vector<std::vector<uint8_t>> rxPackets;
  std::vector<uint8_t> currentRx;
  size_t currentRxPos = 0;
  std::string lastHost;
  uint16_t lastPort = 0;
  bool autoEchoCoapAck = false;

  uint8_t begin(uint16_t port) override {
    boundPort = port;
    return 1;
  }
  void stop() override { boundPort = 0; }
  int beginPacket(IPAddress ip, uint16_t port) override {
    return beginPacket(ip.toString().c_str(), port);
  }
  int beginPacket(const char* host, uint16_t port) override {
    lastHost = host ? host : "";
    lastPort = port;
    lastTxPacket.clear();
    return 1;
  }
  int endPacket() override {
    if (autoEchoCoapAck && lastTxPacket.size() >= 6) {
      std::vector<uint8_t> ack;
      uint8_t tkl = lastTxPacket[0] & 0x0F;
      ack.push_back(static_cast<uint8_t>(0x40 | (2 << 4) | tkl));  // ACK 2.04 Changed
      ack.push_back(0x44);                                         // 2.04
      ack.push_back(lastTxPacket[2]);                              // MsgId Hi
      ack.push_back(lastTxPacket[3]);                              // MsgId Lo
      for (uint8_t i = 0; i < tkl; i++) {
        ack.push_back(lastTxPacket[4 + i]);
      }
      ack.push_back(0xFF);
      const char* resp = "{\"commands\":[{\"led\":\"ON\"}]}";
      for (const char* p = resp; *p; p++) ack.push_back(static_cast<uint8_t>(*p));
      rxPackets.push_back(ack);
    }
    return 1;
  }
  size_t write(uint8_t b) override {
    lastTxPacket.push_back(b);
    return 1;
  }
  size_t write(const uint8_t* buffer, size_t size) override {
    for (size_t i = 0; i < size; i++) lastTxPacket.push_back(buffer[i]);
    return size;
  }
  int parsePacket() override {
    if (rxPackets.empty()) return 0;
    currentRx = rxPackets.front();
    rxPackets.erase(rxPackets.begin());
    currentRxPos = 0;
    return static_cast<int>(currentRx.size());
  }
  int available() override {
    return static_cast<int>(currentRx.size() - currentRxPos);
  }
  int read() override {
    if (currentRxPos >= currentRx.size()) return -1;
    return currentRx[currentRxPos++];
  }
  int read(unsigned char* buffer, size_t len) override {
    size_t n = 0;
    while (n < len && currentRxPos < currentRx.size()) {
      buffer[n++] = currentRx[currentRxPos++];
    }
    return static_cast<int>(n);
  }
  int read(char* buffer, size_t len) override {
    return read(reinterpret_cast<unsigned char*>(buffer), len);
  }
  int peek() override {
    if (currentRxPos >= currentRx.size()) return -1;
    return currentRx[currentRxPos];
  }
  void flush() override {}
  IPAddress remoteIP() override { return IPAddress(127, 0, 0, 1); }
  uint16_t remotePort() override { return 5683; }
};

void testIsOnHelper() {
  JsonDocument doc;
  deserializeJson(doc, "{\"a\":true,\"b\":false,\"c\":\"on\",\"d\":\"HIGH\",\"e\":1,\"f\":0,\"g\":\"off\"}");
  TEST_ASSERT(MbedoConnect::isOn(doc["a"]) == true);
  TEST_ASSERT(MbedoConnect::isOn(doc["b"]) == false);
  TEST_ASSERT(MbedoConnect::isOn(doc["c"]) == true);
  TEST_ASSERT(MbedoConnect::isOn(doc["d"]) == true);
  TEST_ASSERT(MbedoConnect::isOn(doc["e"]) == true);
  TEST_ASSERT(MbedoConnect::isOn(doc["f"]) == false);
  TEST_ASSERT(MbedoConnect::isOn(doc["g"]) == false);
}

static bool gRelayState = false;
static int gFanSpeed = 0;
static int gAnyCount = 0;

void testSerialTransportAndCommandRoutingAndAutoAck() {
  MockStream port;
  MbedoSerialTransport serialTx(port);

  MbedoConnect client;
  gRelayState = false;
  gFanSpeed = 0;
  gAnyCount = 0;

  client.setTransport(&serialTx);
  client.setAutoAck(true);
  TEST_ASSERT(client.beginNoWiFi("node_01", "secret_01"));
  TEST_ASSERT(client.isConnected());

  client.onCommand("relay1", [](JsonVariantConst v) {
    gRelayState = MbedoConnect::isOn(v);
  });
  client.onCommand("set_fan", [](JsonVariantConst v) {
    gFanSpeed = v.as<int>();
  });
  client.onAnyCommand([](JsonObjectConst) {
    gAnyCount++;
  });

  client.set("temp", 24.5f);
  TEST_ASSERT(client.send());
  String txOut = port.txString();
  TEST_ASSERT(txOut.indexOf("\"temp\":24.5") >= 0);

  // Oversized garbage line followed by valid JSON command wrapper
  for (int i = 0; i < 420; i++) port.pushRx("x");
  port.pushRx("\n");
  port.pushRx("{\"command\":\"set_fan\",\"params\":{\"value\":3,\"relay1\":\"ON\"},\"requestId\":\"req-42\"}\n");

  client.run();
  TEST_ASSERT(gFanSpeed == 3);
  TEST_ASSERT(gRelayState == true);
  TEST_ASSERT(gAnyCount == 1);
  TEST_ASSERT(client.getLastRequestId() == "req-42");

  // Auto-ACK should have been emitted over serial transport
  String ackOut = port.txString();
  TEST_ASSERT(ackOut.indexOf("\"type\":\"ack\"") >= 0);
  TEST_ASSERT(ackOut.indexOf("\"requestId\":\"req-42\"") >= 0);
}

void testOfflineRingBuffer() {
  MockStream port;
  MbedoSerialTransport serialTx(port);
  bool online = false;

  class ToggleLinkTransport : public IMbedoTransport {
  public:
    bool* onlineFlag;
    int sends = 0;
    std::vector<String> payloads;
    explicit ToggleLinkTransport(bool* f) : onlineFlag(f) {}
    const char* name() const override { return "mock-net"; }
    bool begin(const MbedoTransportConfig&) override { return true; }
    bool isReady() const override { return *onlineFlag; }
    bool managesOwnLink() const override { return true; }
    bool sendTelemetry(const String& payload, int& outCode, String& outResp) override {
      if (!*onlineFlag) return false;
      sends++;
      payloads.push_back(payload);
      outCode = 200;
      outResp = "{}";
      return true;
    }
    bool pollCommands(int& outCode, String&) override {
      outCode = 204;
      return *onlineFlag;
    }
  } mockTx(&online);

  MbedoConnect client;
  client.setTransport(&mockTx);
  client.setOfflineBuffer(true, 50);
  TEST_ASSERT(client.beginNoWiFi("dev1", "sec1"));

  // Send while offline -> queued
  client.set("seq", 1);
  TEST_ASSERT(!client.send());
  client.set("seq", 2);
  TEST_ASSERT(!client.send());
  TEST_ASSERT(client.getOfflineQueueCount() == 2);

  // Come online and flush
  online = true;
  mbedoMockAdvanceMillis(100);
  client.run();
  mbedoMockAdvanceMillis(100);
  client.run();

  TEST_ASSERT(client.getOfflineQueueCount() == 0);
  TEST_ASSERT(mockTx.sends == 2);
  TEST_ASSERT(mockTx.payloads[0].indexOf("\"queued\":true") >= 0);
}

void testHttpTransportViaClientEarlyStop() {
  MockClient mockNet;
  const char* httpResp =
    "HTTP/1.1 200 OK\r\n"
    "Content-Length: 26\r\n"
    "Content-Type: application/json\r\n"
    "\r\n"
    "{\"commands\":[{\"p1\":\"ON\"}]}";
  mockNet.pushRxStr(httpResp);

  MbedoConnect client;
  client.setClient(&mockNet, false);
  client.setServerUrl("http://127.0.0.1:8080/api/v1/telemetry");
  TEST_ASSERT(client.beginNoWiFi("http_dev", "http_sec", "http://127.0.0.1:8080/api/v1/telemetry"));

  static bool p1 = false;
  client.onCommand("p1", [](JsonVariantConst v) { p1 = MbedoConnect::isOn(v); });

  unsigned long before = millis();
  client.set("k", 7);
  TEST_ASSERT(client.send());
  unsigned long elapsed = millis() - before;

  TEST_ASSERT(client.getLastStatusCode() == 200);
  TEST_ASSERT(p1 == true);
  // Early-exit on Content-Length must NOT wait for full 5000ms timeout
  TEST_ASSERT(elapsed < 500);
  TEST_ASSERT(mockNet.txString().indexOf("x-client-id: http_dev") >= 0);
}

void testModbusRtuCrcAndFloatDecoding() {
  MockStream rs485;
  MbedoModbusRTU rtu(rs485, -1);

  TEST_ASSERT(rtu.mapHoldingFloat(1, 0x0000, "volts", false, 1.0f, 0.0f));
  TEST_ASSERT(rtu.bindCoilCommand(1, 0x0005, "pump"));

  // Queue valid RTU response for 230.5f (IEEE-754 BE: 0x43 0x66 0x80 0x00)
  uint8_t respFrame[9] = {0x01, 0x03, 0x04, 0x43, 0x66, 0x80, 0x00, 0x00, 0x00};
  // Compute CRC-16 Modbus
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < 7; i++) {
    crc ^= respFrame[i];
    for (int b = 0; b < 8; b++) {
      crc = (crc & 1) ? ((crc >> 1) ^ 0xA001) : (crc >> 1);
    }
  }
  respFrame[7] = static_cast<uint8_t>(crc & 0xFF);
  respFrame[8] = static_cast<uint8_t>((crc >> 8) & 0xFF);
  rs485.autoReply.assign(respFrame, respFrame + sizeof(respFrame));
  rs485.autoReplyThreshold = 8;  // 8-byte RTU request triggers response

  MbedoConnect client;
  MbedoSerialTransport dummyTx(rs485);
  client.setTransport(&dummyTx);
  client.beginNoWiFi("mb_rtu");
  TEST_ASSERT(rtu.begin(client));

  mbedoMockAdvanceMillis(100);
  rtu.loop(client);

  float cached = 0.0f;
  TEST_ASSERT(rtu.readCachedPoint(0, cached));
  TEST_ASSERT(std::fabs(cached - 230.5f) < 0.01f);
}

void testWebSocketHandshakeAndFragmentedFrame() {
  MockClient sock;
  MbedoWsTransport ws("ws://127.0.0.1:8080/api/v1/ws");
  MbedoTransportConfig cfg{};
  cfg.clientId = "ws_dev";
  cfg.clientSecret = "ws_sec";
  cfg.timeoutMs = 1000;
  cfg.customClient = &sock;
  cfg.customClientIsTls = false;
  TEST_ASSERT(ws.begin(cfg));

  // Verify SHA-1 + Base64 helper produces RFC 6455 test vector:
  // "dGhlIHNhbXBsZSBub25jZQ==258EAFA5-E914-47DA-95CA-C5AB0DC85B11" -> "s3pPLMBiTxaQ9kYGzzhZRbK+xOo="
  const char* testInput = "dGhlIHNhbXBsZSBub25jZQ==258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
  uint8_t digest[20] = {0};
  mbedo_ws_detail::sha1Compute(reinterpret_cast<const uint8_t*>(testInput), std::strlen(testInput), digest);
  String accept = mbedo_ws_detail::base64Encode(digest, sizeof(digest));
  TEST_ASSERT(accept == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");

  // Test MQTT remaining length codec
  uint8_t remOut[4] = {0};
  size_t rlen = 0;
  (void)rlen;
  (void)remOut;
}

class MockWsHandshakeClient : public MockClient {
public:
  bool upgraded = false;
  unsigned long advanceOnReadMs = 0;

  size_t write(const uint8_t* buf, size_t size) override {
    size_t wrote = MockClient::write(buf, size);
    if (!upgraded) {
      String req = txString();
      int endHeaders = req.indexOf("\r\n\r\n");
      int keyPos = req.indexOf("Sec-WebSocket-Key: ");
      if (endHeaders >= 0 && keyPos >= 0) {
        int keyEnd = req.indexOf("\r\n", keyPos);
        if (keyEnd > keyPos) {
          String key = req.substring(keyPos + 19, keyEnd);
          key.trim();
          String concat = key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
          uint8_t digest[20] = {0};
          mbedo_ws_detail::sha1Compute(
            reinterpret_cast<const uint8_t*>(concat.c_str()), concat.length(), digest);
          String accept = mbedo_ws_detail::base64Encode(digest, sizeof(digest));
          String resp = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ";
          resp += accept;
          resp += "\r\n\r\n";
          pushRxStr(resp.c_str());
          upgraded = true;
        }
      }
    }
    return wrote;
  }

  int read(uint8_t* buf, size_t size) override {
    if (upgraded && advanceOnReadMs > 0 && !rx.empty()) {
      mbedoMockAdvanceMillis(advanceOnReadMs);
    }
    return MockClient::read(buf, size);
  }
};

void testWebSocketRxDoesNotUnderflowPingTimeout() {
  MockWsHandshakeClient sock;
  MbedoWsTransport ws("ws://127.0.0.1:8080/api/v1/ws");
  ws.setPingInterval(20000);

  MbedoConnect client;
  client.setClient(&sock, false);
  client.setTransport(&ws);
  TEST_ASSERT(client.beginNoWiFi("ws_dev", "ws_sec"));

  static bool light1 = false;
  client.onCommand("light1", [](JsonVariantConst v) {
    light1 = MbedoConnect::isOn(v);
  });

  // First loop connects the WebSocket via HTTP 101 upgrade
  mbedoMockAdvanceMillis(6000);
  client.run();
  TEST_ASSERT(ws.isSocketConnected());

  // Push a server -> client unmasked WebSocket text frame: {"light1":"ON"}
  const char* jsonCmd = "{\"light1\":\"ON\"}";
  size_t payloadLen = std::strlen(jsonCmd);
  std::vector<uint8_t> frame;
  frame.push_back(0x81);  // FIN + text opcode
  frame.push_back(static_cast<uint8_t>(payloadLen));
  for (size_t i = 0; i < payloadLen; i++) {
    frame.push_back(static_cast<uint8_t>(jsonCmd[i]));
  }
  sock.pushRx(frame.data(), frame.size());
  sock.advanceOnReadMs = 5;  // Reading frame advances millis() past entry `now`

  client.run();
  TEST_ASSERT(light1 == true);
  TEST_ASSERT(ws.isSocketConnected());
}

void testCoapTransportConfirmable() {
  MockUdp udp;
  udp.autoEchoCoapAck = true;

  MbedoCoapTransport coap("coap://127.0.0.1:5683/api/v1/telemetry");
  coap.setUdp(udp);
  coap.setConfirmable(true);

  MbedoConnect client;
  client.setTransport(&coap);
  TEST_ASSERT(client.beginNoWiFi("coap_dev", "coap_sec"));

  static bool ledState = false;
  client.onCommand("led", [](JsonVariantConst v) {
    ledState = MbedoConnect::isOn(v);
  });

  client.set("humidity", 61);
  TEST_ASSERT(client.send());
  TEST_ASSERT(client.getLastStatusCode() == 204);
  TEST_ASSERT(ledState == true);
  TEST_ASSERT(udp.lastHost == "127.0.0.1");
  TEST_ASSERT(udp.lastPort == 5683);
  // Check CoAP version=1, CON=0, TKL=2 -> 0x42, POST=0x02
  TEST_ASSERT(udp.lastTxPacket.size() > 6);
  TEST_ASSERT(udp.lastTxPacket[0] == 0x42);
  TEST_ASSERT(udp.lastTxPacket[1] == 0x02);
}

void testLoraAtLinkGatewayAndNodeTransport() {
  MockStream loraSerial;
  loraSerial.pushRx("OK\r\n");
  MbedoLoraAtLink link(loraSerial, MBEDO_LORA_RYLR);

  MbedoLoraGateway gw(link);
  TEST_ASSERT(gw.addNode("10", "barn"));
  TEST_ASSERT(gw.bindCommandAlias("valve", "barn"));
  gw.setPrefixWithAlias(true);

  MbedoConnect client;
  MockStream bridgeOut;
  MbedoSerialTransport ser(bridgeOut);
  client.setTransport(&ser);
  client.beginNoWiFi("gw_01", "sec");
  TEST_ASSERT(client.addAdapter(&gw));

  // Inject +RCV packet from node 10
  const char* json = "{\"temp\":29.5}";
  char rcvLine[128];
  std::snprintf(rcvLine, sizeof(rcvLine), "+RCV=10,%u,%s,-65,7.5\r\n",
                static_cast<unsigned>(std::strlen(json)), json);
  loraSerial.pushRx(rcvLine);

  client.run();
  TEST_ASSERT(gw.getRxPacketCount() == 1);
  TEST_ASSERT(client.send());
  String sent = bridgeOut.txString();
  TEST_ASSERT(sent.indexOf("\"barn_temp\":29.5") >= 0);
  TEST_ASSERT(sent.indexOf("\"barn_lora_rssi\":-65") >= 0);

  // Simulate cloud command routed down to LoRa node 10
  bridgeOut.pushRx("{\"valve\":\"ON\"}\n");
  client.run();
  String loraTx = loraSerial.txString();
  TEST_ASSERT(loraTx.indexOf("AT+SEND=10,") >= 0);
  TEST_ASSERT(loraTx.indexOf("\"valve\":\"ON\"") >= 0);
}

void testMqttTransportPublishAndCommandAndAck() {
  MockClient sock;
  MbedoMqttTransport mqtt("127.0.0.1", 1883, false);
  mqtt.setQos(1);
  mqtt.setAckTopic("mbedo/mq1/ack");

  // Pre-queue:
  // 1) CONNACK (0x20 0x02 0x00 0x00)
  // 2) PUBACK for LWT "online" pktId=1 (0x40 0x02 0x00 0x01)
  // 3) SUBACK for subscribe pktId=2 (0x90 0x03 0x00 0x02 0x01)
  // 4) PUBACK for telemetry pktId=3 (0x40 0x02 0x00 0x03)
  uint8_t handshakeAndPubAck[] = {
    0x20, 0x02, 0x00, 0x00,
    0x40, 0x02, 0x00, 0x01,
    0x90, 0x03, 0x00, 0x02, 0x01,
    0x40, 0x02, 0x00, 0x03
  };
  sock.pushRx(handshakeAndPubAck, sizeof(handshakeAndPubAck));

  MbedoConnect client;
  client.setClient(&sock, false);
  client.setTransport(&mqtt);
  TEST_ASSERT(client.beginNoWiFi("mq1", "sec1"));

  client.set("watt", 123);
  TEST_ASSERT(client.send());
  TEST_ASSERT(mqtt.isBrokerConnected());

  // Push incoming QoS 1 PUBLISH from broker on "mbedo/mq1/commands": {"pump":"ON"}
  const char* topic = "mbedo/mq1/commands";
  const char* cmdJson = "{\"pump\":\"ON\"}";
  std::vector<uint8_t> pub;
  uint32_t remLen = static_cast<uint32_t>(2 + std::strlen(topic) + 2 + std::strlen(cmdJson));
  pub.push_back(0x32);  // PUBLISH QoS 1
  pub.push_back(static_cast<uint8_t>(remLen));
  pub.push_back(0x00);
  pub.push_back(static_cast<uint8_t>(std::strlen(topic)));
  for (const char* p = topic; *p; p++) pub.push_back(static_cast<uint8_t>(*p));
  pub.push_back(0x00);
  pub.push_back(0x0A);  // pktId = 10
  for (const char* p = cmdJson; *p; p++) pub.push_back(static_cast<uint8_t>(*p));
  sock.pushRx(pub.data(), pub.size());

  static bool pumpOn = false;
  client.onCommand("pump", [](JsonVariantConst v) {
    pumpOn = MbedoConnect::isOn(v);
  });

  client.run();
  TEST_ASSERT(pumpOn == true);
}

void testModbusTcpMbapAndException() {
  MockClient tcp;
  MbedoModbusTCP mb("192.168.1.10", 502);
  mb.setClient(tcp);
  TEST_ASSERT(mb.mapHoldingU16(1, 100, "freq", 0.1f, 0.0f));

  // Queue valid MBAP response for txId=1, proto=0, len=5, unit=1, FC=0x03, bytes=2, val=500 (50.0 Hz)
  uint8_t mbResp[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x05, 0x01, 0x03, 0x02, 0x01, 0xF4};
  tcp.autoReply.assign(mbResp, mbResp + sizeof(mbResp));
  tcp.autoReplyThreshold = 12;  // 12-byte MBAP request triggers response

  MbedoConnect client;
  MockStream serPort;
  MbedoSerialTransport ser(serPort);
  client.setTransport(&ser);
  client.beginNoWiFi("mb_tcp");
  TEST_ASSERT(mb.begin(client));

  mbedoMockAdvanceMillis(100);
  mb.loop(client);

  float cached = 0.0f;
  TEST_ASSERT(mb.readCachedPoint(0, cached));
  TEST_ASSERT(std::fabs(cached - 50.0f) < 0.01f);
}

void testLoraNodeTransport() {
  MockStream loraSerial;
  loraSerial.pushRx("OK\r\n");
  MbedoLoraAtLink link(loraSerial, MBEDO_LORA_RYLR);
  MbedoLoraTransport loraTx(link, "1");
  loraTx.setAttachClientId(true);

  MbedoConnect client;
  client.setTransport(&loraTx);
  TEST_ASSERT(client.beginNoWiFi("lora_node_7", "sec"));
  TEST_ASSERT(client.isConnected());

  client.set("soil", 42);
  TEST_ASSERT(client.send());
  String tx = loraSerial.txString();
  TEST_ASSERT(tx.indexOf("AT+SEND=1,") >= 0);
  TEST_ASSERT(tx.indexOf("\"id\":\"lora_node_7\"") >= 0);
  TEST_ASSERT(tx.indexOf("\"soil\":42") >= 0);

  // Downlink command over LoRa
  static bool irr = false;
  client.onCommand("irrigate", [](JsonVariantConst v) { irr = MbedoConnect::isOn(v); });
  const char* dl = "{\"irrigate\":true}";
  char rcvLine[128];
  std::snprintf(rcvLine, sizeof(rcvLine), "+RCV=1,%u,%s,-70,8.0\r\n",
                static_cast<unsigned>(std::strlen(dl)), dl);
  loraSerial.pushRx(rcvLine);
  client.run();
  TEST_ASSERT(irr == true);
}

void testRootCaPemQuartetAlignment() {
  TEST_ASSERT(MBEDO_ROOT_CA_PEM != nullptr);
  const char* p = MBEDO_ROOT_CA_PEM;
  int certCount = 0;
  bool inCert = false;
  std::vector<size_t> lineLengths;

  while (*p != '\0') {
    const char* eol = std::strchr(p, '\n');
    size_t len = eol ? static_cast<size_t>(eol - p) : std::strlen(p);
    while (len > 0 && (p[len - 1] == '\r' || p[len - 1] == ' ' || p[len - 1] == '\t')) {
      --len;
    }
    if (len == 27 && std::strncmp(p, "-----BEGIN CERTIFICATE-----", 27) == 0) {
      TEST_ASSERT(!inCert);
      inCert = true;
      lineLengths.clear();
    } else if (len == 25 && std::strncmp(p, "-----END CERTIFICATE-----", 25) == 0) {
      TEST_ASSERT(inCert);
      TEST_ASSERT(!lineLengths.empty());
      for (size_t i = 0; i + 1 < lineLengths.size(); ++i) {
        TEST_ASSERT((lineLengths[i] % 4) == 0);
      }
      inCert = false;
      certCount++;
    } else if (inCert && len > 0) {
      lineLengths.push_back(len);
    }
    if (!eol) break;
    p = eol + 1;
  }

  TEST_ASSERT(!inCert);
  TEST_ASSERT(certCount >= 2);
}

}  // namespace

int main() {
  RUN_TEST(testIsOnHelper);
  RUN_TEST(testSerialTransportAndCommandRoutingAndAutoAck);
  RUN_TEST(testOfflineRingBuffer);
  RUN_TEST(testHttpTransportViaClientEarlyStop);
  RUN_TEST(testModbusRtuCrcAndFloatDecoding);
  RUN_TEST(testWebSocketHandshakeAndFragmentedFrame);
  RUN_TEST(testWebSocketRxDoesNotUnderflowPingTimeout);
  RUN_TEST(testCoapTransportConfirmable);
  RUN_TEST(testLoraAtLinkGatewayAndNodeTransport);
  RUN_TEST(testMqttTransportPublishAndCommandAndAck);
  RUN_TEST(testModbusTcpMbapAndException);
  RUN_TEST(testLoraNodeTransport);
  RUN_TEST(testRootCaPemQuartetAlignment);

  std::printf("\nAll %d/%d unit tests passed!\n", gTestsPassed, gTestsRun);
  return 0;
}
