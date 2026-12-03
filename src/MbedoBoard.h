#pragma once

#include <Arduino.h>
#include <Client.h>

/**
 * Centralized board/connectivity detection for MbedoConnect-Arduino.
 *
 * Supported Wi-Fi boards automatically detected:
 *   - ESP32 family (DevKit, S2, S3, C3, C6, Nano ESP32)
 *   - ESP8266 family (NodeMCU, D1 Mini, ESP-12)
 *   - Raspberry Pi Pico W / Pico 2 W (earlephilhower rp2040)
 *   - Arduino UNO R4 WiFi (renesas_uno)
 *   - Arduino Nano 33 IoT / MKR WiFi 1010 / UNO WiFi Rev2 (WiFiNINA)
 *   - Arduino GIGA R1 WiFi / Portenta H7 (mbed)
 *   - VEGA ARIES IoT v2.0 (VEGA_WiFiNINA — define MBEDO_USE_VEGA_WIFININA if macro absent)
 *   - ESP-AT / VEGA ARIES v3.0 (define MBEDO_USE_WIFI_ESP_AT before #include <MbedoConnect.h>)
 *
 * Non-Wi-Fi boards (Arduino Mega/Uno, STM32, UNO R4 Minima, Pico, Ethernet shields,
 * Cellular/TinyGSM, or when MBEDO_NO_WIFI is defined) compile with zero WiFi headers
 * and connect via Mbedo.setClient(&ethClient) + Mbedo.beginNoWiFi(...) or MbedoSerialTransport.
 */

#ifndef MBEDO_NO_WIFI
  #define MBEDO_NO_WIFI 0
#endif

#if MBEDO_NO_WIFI || defined(MBEDO_COMPILING_CORE_CPP)
  #define MBEDO_HAS_WIFI 0
#elif defined(ESP32)
  #define MBEDO_HAS_WIFI 1
  #define MBEDO_WIFI_IS_ESP32 1
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
  #include <HTTPClient.h>
#elif defined(ESP8266)
  #define MBEDO_HAS_WIFI 1
  #define MBEDO_WIFI_IS_ESP8266 1
  #include <ESP8266WiFi.h>
  #include <WiFiClientSecure.h>
  #include <ESP8266HTTPClient.h>
#elif defined(ARDUINO_RASPBERRY_PI_PICO_W) || defined(ARDUINO_RASPBERRY_PI_PICO_2W) || defined(PICO_CYW43_SUPPORTED)
  #define MBEDO_HAS_WIFI 1
  #define MBEDO_WIFI_IS_RP2040 1
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
  #include <HTTPClient.h>
#elif defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_UNOWIFIR4)
  #define MBEDO_HAS_WIFI 1
  #define MBEDO_WIFI_IS_WIFIS3 1
  #include <WiFiS3.h>
#elif defined(MBEDO_USE_VEGA_WIFININA) || defined(ARDUINO_ARIES_IOT_V2)
  #define MBEDO_HAS_WIFI 1
  #define MBEDO_WIFI_IS_VEGA_NINA 1
  #include <SPI.h>
  #include <WiFi.h>
#elif defined(ARDUINO_SAMD_NANO_33_IOT) || defined(ARDUINO_SAMD_MKRWIFI1010) || defined(ARDUINO_SAMD_MKRVIDOR4000) || defined(ARDUINO_AVR_UNO_WIFI_REV2) || defined(MBEDO_USE_WIFI_NINA)
  #define MBEDO_HAS_WIFI 1
  #define MBEDO_WIFI_IS_NINA 1
  #include <SPI.h>
  #include <WiFiNINA.h>
#elif defined(ARDUINO_GIGA) || defined(ARDUINO_PORTENTA_H7_M7) || defined(ARDUINO_ARCH_MBED_GIGA) || defined(ARDUINO_ARCH_MBED_PORTENTA)
  #define MBEDO_HAS_WIFI 1
  #define MBEDO_WIFI_IS_MBED 1
  #include <WiFi.h>
  #include <WiFiSSLClient.h>
#elif defined(MBEDO_USE_WIFI_ESP_AT)
  #define MBEDO_HAS_WIFI 1
  #define MBEDO_WIFI_IS_ESP_AT 1
  #include <WiFiEspAT.h>
#else
  #define MBEDO_HAS_WIFI 0
#endif

#ifndef MBEDO_WIFI_IS_ESP32
  #define MBEDO_WIFI_IS_ESP32 0
#endif
#ifndef MBEDO_WIFI_IS_ESP8266
  #define MBEDO_WIFI_IS_ESP8266 0
#endif
#ifndef MBEDO_WIFI_IS_RP2040
  #define MBEDO_WIFI_IS_RP2040 0
#endif
#ifndef MBEDO_WIFI_IS_WIFIS3
  #define MBEDO_WIFI_IS_WIFIS3 0
#endif
#ifndef MBEDO_WIFI_IS_VEGA_NINA
  #define MBEDO_WIFI_IS_VEGA_NINA 0
#endif
#ifndef MBEDO_WIFI_IS_NINA
  #define MBEDO_WIFI_IS_NINA 0
#endif
#ifndef MBEDO_WIFI_IS_MBED
  #define MBEDO_WIFI_IS_MBED 0
#endif
#ifndef MBEDO_WIFI_IS_ESP_AT
  #define MBEDO_WIFI_IS_ESP_AT 0
#endif

#if MBEDO_WIFI_IS_ESP32 || MBEDO_WIFI_IS_ESP8266 || MBEDO_WIFI_IS_RP2040
  #define MBEDO_HAS_NATIVE_HTTPCLIENT 1
#else
  #define MBEDO_HAS_NATIVE_HTTPCLIENT 0
#endif

#if MBEDO_WIFI_IS_ESP8266 || MBEDO_WIFI_IS_RP2040
  #define MBEDO_HAS_BEARSSL 1
#else
  #define MBEDO_HAS_BEARSSL 0
#endif

#if MBEDO_HAS_WIFI && !MBEDO_WIFI_IS_ESP_AT
  #define MBEDO_HAS_SSL_CLIENT 1
#else
  #define MBEDO_HAS_SSL_CLIENT 0
#endif

typedef bool (*MbedoLinkReadyCallback)();
typedef bool (*MbedoClientExecFn)(Client* client, void* ctx);

/**
 * Runtime Wi-Fi dispatch table registered by the sketch translation unit when
 * MBEDO_HAS_WIFI is active. Allows core .cpp units to avoid forcing external Wi-Fi
 * headers (such as WiFiNINA.h on SAMD) when a sketch sets #define MBEDO_NO_WIFI 1.
 */
struct MbedoWifiOps {
  bool (*isConnected)();
  long (*rssi)();
  int (*statusCode)();
  void (*begin)(const char* ssid, const char* pass);
  void (*reconnect)(const char* ssid, const char* pass);
  void (*printLocalIp)();
  bool (*needsNtpSync)();
  void (*kickNtp)();
  bool (*withHttpClient)(bool useHttps, MbedoClientExecFn execFn, void* ctx);
};

extern const MbedoWifiOps* mbedoGetWifiOps();
extern void mbedoRegisterWifiOps(const MbedoWifiOps* ops);

inline bool mbedoCheckDefaultLinkReady() {
  const MbedoWifiOps* ops = mbedoGetWifiOps();
  if (ops && ops->isConnected) {
    return ops->isConnected();
  }
#if MBEDO_HAS_WIFI
  return WiFi.status() == WL_CONNECTED;
#else
  return true;
#endif
}

#if MBEDO_HAS_WIFI && !defined(MBEDO_COMPILING_CORE_CPP)
namespace mbedo_board_detail {
inline bool wifiIsConnected() {
  return WiFi.status() == WL_CONNECTED;
}

inline long wifiRssi() {
  return WiFi.RSSI();
}

inline int wifiStatusCode() {
  return static_cast<int>(WiFi.status());
}

inline void wifiBegin(const char* ssid, const char* pass) {
#if defined(WL_NO_MODULE)
  if (WiFi.status() == WL_NO_MODULE) {
    Serial.println(F("[MbedoConnect] Wi-Fi module not detected (WL_NO_MODULE)."));
    return;
  }
#endif
#if MBEDO_WIFI_IS_ESP32 || MBEDO_WIFI_IS_ESP8266
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
#elif MBEDO_WIFI_IS_RP2040
  WiFi.mode(WIFI_STA);
#endif
#if MBEDO_WIFI_IS_ESP8266
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.disconnect(false);
    delay(50);
  }
#endif
  WiFi.begin(ssid, pass);
}

inline void wifiReconnect(const char* ssid, const char* pass) {
#if MBEDO_WIFI_IS_ESP32
  (void)ssid;
  (void)pass;
  WiFi.reconnect();
#else
  WiFi.begin(ssid, pass);
#endif
}

inline void wifiPrintLocalIp() {
  Serial.print(WiFi.localIP());
}

inline bool wifiNeedsNtpSync() {
#if MBEDO_HAS_BEARSSL
  return time(nullptr) < 1700000000L;
#else
  return false;
#endif
}

inline void wifiKickNtp() {
#if MBEDO_HAS_BEARSSL
  #if MBEDO_WIFI_IS_RP2040
  NTP.begin("pool.ntp.org", "time.google.com");
  #else
  configTime(0, 0, "pool.ntp.org", "time.google.com", "time.nist.gov");
  #endif
#endif
}

inline bool wifiWithHttpClient(bool useHttps, MbedoClientExecFn execFn, void* ctx) {
#if MBEDO_HAS_NATIVE_HTTPCLIENT
  (void)useHttps;
  (void)execFn;
  (void)ctx;
  return false;
#elif MBEDO_HAS_SSL_CLIENT
  if (useHttps) {
    WiFiSSLClient sslClient;
    return execFn(&sslClient, ctx);
  }
  WiFiClient plainClient;
  return execFn(&plainClient, ctx);
#else
  if (useHttps) {
    Serial.println(F("[MbedoHttp] Wi-Fi backend has no native TLS; configure http:// URL or inject SSL Client."));
    return false;
  }
  WiFiClient plainClient;
  return execFn(&plainClient, ctx);
#endif
}

struct WifiOpsAutoReg {
  WifiOpsAutoReg() {
    static const MbedoWifiOps ops = {
      wifiIsConnected,
      wifiRssi,
      wifiStatusCode,
      wifiBegin,
      wifiReconnect,
      wifiPrintLocalIp,
      wifiNeedsNtpSync,
      wifiKickNtp,
      wifiWithHttpClient
    };
    mbedoRegisterWifiOps(&ops);
  }
};

static WifiOpsAutoReg gWifiOpsAutoReg;
}  // namespace mbedo_board_detail
#endif
