#include <MbedoConnect.h>
#include <MbedoOta.h>
#include <MbedoCaptivePortal.h>

/**
 * Production Zero-Touch Provisioning + HTTPS OTA Firmware Update Example (ESP32 & ESP8266).
 * - Launches a SoftAP Captive Portal ("MbedoConnect-XXXX" at 192.168.4.1) if unprovisioned or offline.
 * - Listens for cloud "ota_update" commands with TLS Root CA verification and progress logging.
 */

MbedoOta ota;
MbedoCaptivePortal portal("MbedoConnect");

void setup() {
  Serial.begin(115200);

  Mbedo.setOfflineBuffer(true);
  Mbedo.setAutoAck(true);

#if defined(ESP32)
  Mbedo.beginFromPreferences();
#else
  Mbedo.begin("YOUR_CLIENT_ID", "YOUR_CLIENT_SECRET", "YOUR_WIFI_SSID", "YOUR_WIFI_PASS");
#endif

  ota.onProgress([](size_t written, size_t total) {
    if (total > 0) {
      Serial.printf("[OTA] %u / %u bytes (%u%%)\n",
                    static_cast<unsigned>(written),
                    static_cast<unsigned>(total),
                    static_cast<unsigned>((written * 100) / total));
    }
  });

  portal.setAutoStartOnDisconnect(true, 20000);
  Mbedo.addAdapter(&ota);
  Mbedo.addAdapter(&portal);
}

void loop() {
  Mbedo.run();

  if (Mbedo.every(5000) && !portal.isPortalActive()) {
    Mbedo.set("fw_version", "1.3.1");
    Mbedo.set("free_heap", static_cast<long>(ESP.getFreeHeap()));
    Mbedo.send();
  }
}
