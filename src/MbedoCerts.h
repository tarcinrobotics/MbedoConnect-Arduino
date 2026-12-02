#pragma once

/**
 * Long-lived Trusted Root CA Bundle for Mbedo Connect HTTPS TLS:
 *   1. Google Trust Services GTS Root R4 (valid through 2036 — Cloudflare Universal SSL)
 *   2. Internet Security Research Group ISRG Root X1 (valid through 2035 — Let's Encrypt)
 *
 * Defined once in MbedoConnect.cpp (in PROGMEM on ESP8266) to avoid duplicating
 * ~2.4 KB across translation units and consuming DRAM (.rodata).
 */
extern const char MBEDO_ROOT_CA_PEM[];
