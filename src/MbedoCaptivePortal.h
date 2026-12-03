#pragma once

#include <Arduino.h>
#include "MbedoConnect.h"
#include "MbedoAdapter.h"

#if defined(ESP32) || defined(ESP8266)

#if defined(ESP32)
  #include <WiFi.h>
  #include <WebServer.h>
  #include <DNSServer.h>
  using MbedoPortalWebServer = WebServer;
#else
  #include <ESP8266WiFi.h>
  #include <ESP8266WebServer.h>
  #include <DNSServer.h>
  using MbedoPortalWebServer = ESP8266WebServer;
#endif

typedef void (*MbedoPortalSavedCallback)(
  const char* clientId,
  const char* clientSecret,
  const char* ssid,
  const char* pass,
  const char* serverUrl
);

/**
 * Header-only zero-dependency Wi-Fi SoftAP Captive Portal provisioning adapter for ESP32 & ESP8266.
 * Serves a responsive setup UI on 192.168.4.1 with Wi-Fi scanning, saves credentials into
 * ESP32 NVS Flash (or passes them to Mbedo.begin / callback), and switches cleanly back to STA.
 */
class MbedoCaptivePortal : public IMbedoProtocolAdapter {
public:
  inline explicit MbedoCaptivePortal(
    const char* apPrefix = "MbedoConnect",
    const char* apPassword = nullptr
  );
  inline ~MbedoCaptivePortal() override;

  const char* name() const override { return "captive-portal"; }
  inline bool begin(MbedoConnect& client) override;
  inline void loop(MbedoConnect& client) override;

  inline bool startPortal();
  inline void stopPortal();
  bool isPortalActive() const { return _active; }
  const String& getApSsid() const { return _apSsid; }

  inline void setAutoStartOnDisconnect(bool enabled, unsigned long offlineDelayMs = 20000);
  inline void onCredentialsSaved(MbedoPortalSavedCallback callback);

private:
  MbedoConnect* _client;
  String _apPrefix;
  String _apPassword;
  String _apSsid;
  bool _active;
  bool _autoStart;
  unsigned long _offlineDelayMs;
  unsigned long _disconnectedSinceMs;
  unsigned long _stopScheduledMs;

  DNSServer* _dns;
  MbedoPortalWebServer* _web;
  MbedoPortalSavedCallback _savedCallback;

  inline void buildApSsid();
  inline void handleRoot();
  inline void handleScan();
  inline void handleSave();
  inline void handleRedirect();
};

inline MbedoCaptivePortal::MbedoCaptivePortal(const char* apPrefix, const char* apPassword)
  : _client(nullptr),
    _apPrefix(apPrefix && strlen(apPrefix) > 0 ? apPrefix : "MbedoConnect"),
    _apPassword(apPassword ? apPassword : ""),
    _active(false),
    _autoStart(true),
    _offlineDelayMs(20000),
    _disconnectedSinceMs(0),
    _stopScheduledMs(0),
    _dns(nullptr),
    _web(nullptr),
    _savedCallback(nullptr) {}

inline MbedoCaptivePortal::~MbedoCaptivePortal() {
  stopPortal();
}

inline void MbedoCaptivePortal::setAutoStartOnDisconnect(bool enabled, unsigned long offlineDelayMs) {
  _autoStart = enabled;
  _offlineDelayMs = offlineDelayMs >= 3000 ? offlineDelayMs : 3000;
}

inline void MbedoCaptivePortal::onCredentialsSaved(MbedoPortalSavedCallback callback) {
  _savedCallback = callback;
}

inline void MbedoCaptivePortal::buildApSsid() {
  uint8_t mac[6] = {0};
  WiFi.macAddress(mac);
  char suffix[8];
  snprintf(suffix, sizeof(suffix), "-%02X%02X", mac[4], mac[5]);
  _apSsid = _apPrefix + suffix;
}

inline bool MbedoCaptivePortal::begin(MbedoConnect& client) {
  _client = &client;
  buildApSsid();
  if (_autoStart && WiFi.status() != WL_CONNECTED && client.getClientId().length() == 0) {
    return startPortal();
  }
  return true;
}

inline bool MbedoCaptivePortal::startPortal() {
  if (_active) return true;
  buildApSsid();

  WiFi.mode(WIFI_AP_STA);
  IPAddress apIp(192, 168, 4, 1);
  IPAddress subnet(255, 255, 255, 0);
  WiFi.softAPConfig(apIp, apIp, subnet);

  bool apOk = (_apPassword.length() >= 8)
    ? WiFi.softAP(_apSsid.c_str(), _apPassword.c_str())
    : WiFi.softAP(_apSsid.c_str());

  if (!apOk) {
    Serial.println(F("[MbedoPortal] Failed to start SoftAP."));
    return false;
  }

  _dns = new DNSServer();
  _dns->start(53, "*", apIp);

  _web = new MbedoPortalWebServer(80);
  _web->on("/", HTTP_GET, [this]() { handleRoot(); });
  _web->on("/scan", HTTP_GET, [this]() { handleScan(); });
  _web->on("/save", HTTP_POST, [this]() { handleSave(); });
  _web->onNotFound([this]() { handleRedirect(); });
  _web->begin();

  _active = true;
  _stopScheduledMs = 0;

  Serial.print(F("[MbedoPortal] Captive portal active -> SSID: "));
  Serial.print(_apSsid);
  Serial.println(F(" (http://192.168.4.1)"));
  return true;
}

inline void MbedoCaptivePortal::stopPortal() {
  if (!_active && !_dns && !_web) return;
  if (_web) {
    _web->stop();
    delete _web;
    _web = nullptr;
  }
  if (_dns) {
    _dns->stop();
    delete _dns;
    _dns = nullptr;
  }
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  _active = false;
  _stopScheduledMs = 0;
  Serial.println(F("[MbedoPortal] Captive portal stopped."));
}

inline void MbedoCaptivePortal::handleRoot() {
  static const char PORTAL_HTML_HEAD[] PROGMEM = R"HTML(<!doctype html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Mbedo Connect Setup</title>
<style>
body{font-family:system-ui,-apple-system,sans-serif;background:#0f172a;color:#e2e8f0;margin:0;padding:20px}
.card{max-width:420px;margin:24px auto;background:#1e293b;border-radius:14px;padding:22px;box-shadow:0 10px 30px rgba(0,0,0,.35)}
h2{margin:0 0 6px;font-size:20px;color:#38bdf8}p{margin:0 0 16px;font-size:13px;color:#94a3b8}
label{display:block;font-size:12px;margin:12px 0 4px;color:#cbd5e1}
input,select{width:100%;box-sizing:border-box;padding:10px;border-radius:8px;border:1px solid #334155;background:#0f172a;color:#f8fafc;font-size:14px}
button{width:100%;margin-top:16px;padding:11px;border:0;border-radius:8px;background:#0284c7;color:#fff;font-weight:600;font-size:14px;cursor:pointer}
.btn-sec{background:#334155;margin-top:8px;font-size:12px;padding:8px}
</style></head><body><div class="card">
<h2>Mbedo Connect Setup</h2><p>Provision Wi-Fi &amp; device credentials securely.</p>
<form method="POST" action="/save">
<label>Wi-Fi Network (SSID)</label><input id="ssid" name="ssid" required placeholder="Select or type SSID">
<button type="button" class="btn-sec" onclick="scan()">Scan Nearby Wi-Fi</button>
<div id="nets" style="margin-top:6px"></div>
<label>Wi-Fi Password</label><input name="pass" type="password" placeholder="Leave blank if open">
<label>Mbedo Client ID</label><input name="clientId" required placeholder="esp32_device_01">
<label>Mbedo Client Secret</label><input name="clientSecret" type="password" required placeholder="sec_...">
<label>Ingestion URL (Optional)</label><input name="serverUrl" placeholder="https://connect.mbedo.in/api/v1/telemetry">
<button type="submit">Save &amp; Connect</button></form>
<script>
async function scan(){
 const el=document.getElementById('nets');el.innerHTML='<small>Scanning...</small>';
 try{const r=await fetch('/scan');const a=await r.json();
 let s='<select onchange="document.getElementById(\'ssid\').value=this.value"><option value="">-- Choose Wi-Fi --</option>';
 a.forEach(n=>{s+='<option value="'+n.ssid+'">'+n.ssid+' ('+n.rssi+' dBm)</option>';});
 el.innerHTML=s+'</select>';}catch(e){el.innerHTML='<small>Scan failed</small>';}
}
</script></div></body></html>)HTML";

  if (_web) {
    _web->send_P(200, PSTR("text/html"), PORTAL_HTML_HEAD);
  }
}

inline void MbedoCaptivePortal::handleRedirect() {
  if (_web) {
    _web->sendHeader("Location", "http://192.168.4.1/", true);
    _web->send(302, "text/plain", "");
  }
}

inline void MbedoCaptivePortal::handleScan() {
  if (!_web) return;
  int n = WiFi.scanNetworks();
  String json;
  json.reserve(n > 0 ? static_cast<unsigned int>(n) * 48U + 4U : 4U);
  json += '[';
  for (int i = 0; i < n; i++) {
    if (i > 0) json += ',';
    String ssid = WiFi.SSID(i);
    ssid.replace(F("\\"), F("\\\\"));
    ssid.replace(F("\""), F("\\\""));
    json += F("{\"ssid\":\"");
    json += ssid;
    json += F("\",\"rssi\":");
    json += WiFi.RSSI(i);
    json += '}';
  }
  json += ']';
  WiFi.scanDelete();
  _web->send(200, F("application/json"), json);
}

inline void MbedoCaptivePortal::handleSave() {
  if (!_web) return;

  String ssid = _web->arg("ssid");
  String pass = _web->arg("pass");
  String clientId = _web->arg("clientId");
  String clientSecret = _web->arg("clientSecret");
  String serverUrl = _web->arg("serverUrl");

  ssid.trim();
  clientId.trim();
  clientSecret.trim();
  serverUrl.trim();

  if (ssid.length() == 0 || clientId.length() == 0 || clientSecret.length() == 0) {
    _web->send(400, "text/html", "<html><body><h3>Missing required fields (SSID, Client ID, Client Secret).</h3><a href='/'>Back</a></body></html>");
    return;
  }

  _web->send(200, "text/html",
    "<html><body style='font-family:sans-serif;background:#0f172a;color:#e2e8f0;padding:24px'>"
    "<h2>Credentials Saved</h2><p>Connecting to Wi-Fi and Mbedo Connect...</p></body></html>");

  if (_savedCallback) {
    _savedCallback(
      clientId.c_str(),
      clientSecret.c_str(),
      ssid.c_str(),
      pass.c_str(),
      serverUrl.length() > 0 ? serverUrl.c_str() : nullptr
    );
  }

  if (_client) {
#if defined(ESP32)
    _client->saveCredentials(
      clientId.c_str(),
      clientSecret.c_str(),
      ssid.c_str(),
      pass.c_str(),
      serverUrl.length() > 0 ? serverUrl.c_str() : nullptr
    );
    _client->beginFromPreferences();
#else
    _client->begin(
      clientId.c_str(),
      clientSecret.c_str(),
      ssid.c_str(),
      pass.c_str(),
      serverUrl.length() > 0 ? serverUrl.c_str() : MBEDO_DEFAULT_SERVER_URL
    );
#endif
  }

  _stopScheduledMs = millis() + 2000;
}

inline void MbedoCaptivePortal::loop(MbedoConnect& client) {
  (void)client;
  unsigned long now = millis();

  if (_active) {
    if (_dns) _dns->processNextRequest();
    if (_web) _web->handleClient();

    if (_stopScheduledMs > 0 && now >= _stopScheduledMs) {
      stopPortal();
      return;
    }
    if (WiFi.status() == WL_CONNECTED && _stopScheduledMs == 0) {
      _stopScheduledMs = now + 2000;
    }
    return;
  }

  if (_autoStart) {
    if (WiFi.status() == WL_CONNECTED) {
      _disconnectedSinceMs = 0;
    } else {
      if (_disconnectedSinceMs == 0) {
        _disconnectedSinceMs = now;
      } else if (now - _disconnectedSinceMs >= _offlineDelayMs) {
        startPortal();
      }
    }
  }
}

#endif
