#pragma once

/**
 * Compile-time overridable defaults for MbedoConnect.
 * Define MBEDO_LOW_MEMORY (or specific overrides) before #include <MbedoConnect.h>
 * to tune static RAM usage on constrained boards.
 */
#if !defined(MBEDO_LOW_MEMORY) && (defined(ESP8266) || defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS) || defined(ARDUINO_ARCH_AVR) || defined(ARDUINO_ARCH_SAMD))
  #define MBEDO_LOW_MEMORY 1
#endif

#ifndef MBEDO_JSON_DOC_SIZE
  #if defined(ARDUINO_ARCH_AVR)
    #define MBEDO_JSON_DOC_SIZE 256
  #elif defined(MBEDO_LOW_MEMORY)
    #define MBEDO_JSON_DOC_SIZE 512
  #else
    #define MBEDO_JSON_DOC_SIZE 1024
  #endif
#endif

#ifndef MBEDO_DEFAULT_SERVER_URL
#define MBEDO_DEFAULT_SERVER_URL "https://connect.mbedo.in/api/v1/telemetry"
#endif

#ifndef MBEDO_DEFAULT_COMMANDS_URL
#define MBEDO_DEFAULT_COMMANDS_URL "https://connect.mbedo.in/api/v1/commands/pending"
#endif

#ifndef MBEDO_DEFAULT_ACK_URL
#define MBEDO_DEFAULT_ACK_URL "https://connect.mbedo.in/api/v1/commands/ack"
#endif

#ifndef MBEDO_DEFAULT_WS_URL
#define MBEDO_DEFAULT_WS_URL "wss://connect.mbedo.in/api/v1/ws"
#endif

#ifndef MBEDO_PUSH_QUEUE_SIZE
  #if defined(ARDUINO_ARCH_AVR)
    #define MBEDO_PUSH_QUEUE_SIZE 2
  #elif defined(MBEDO_LOW_MEMORY)
    #define MBEDO_PUSH_QUEUE_SIZE 3
  #else
    #define MBEDO_PUSH_QUEUE_SIZE 4
  #endif
#endif

#ifndef MBEDO_OFFLINE_QUEUE_SIZE
  #if defined(ARDUINO_ARCH_AVR)
    #define MBEDO_OFFLINE_QUEUE_SIZE 2
  #elif defined(MBEDO_LOW_MEMORY)
    #define MBEDO_OFFLINE_QUEUE_SIZE 4
  #else
    #define MBEDO_OFFLINE_QUEUE_SIZE 8
  #endif
#endif

#ifndef MBEDO_MAX_COMMAND_HANDLERS
  #if defined(ARDUINO_ARCH_AVR)
    #define MBEDO_MAX_COMMAND_HANDLERS 6
  #elif defined(MBEDO_LOW_MEMORY)
    #define MBEDO_MAX_COMMAND_HANDLERS 8
  #else
    #define MBEDO_MAX_COMMAND_HANDLERS 16
  #endif
#endif

#ifndef MBEDO_MAX_ADAPTERS
  #ifdef MBEDO_LOW_MEMORY
    #define MBEDO_MAX_ADAPTERS 4
  #else
    #define MBEDO_MAX_ADAPTERS 8
  #endif
#endif

#ifndef MBEDO_MODBUS_MAX_POINTS
#define MBEDO_MODBUS_MAX_POINTS 16
#endif

#ifndef MBEDO_MODBUS_MAX_COMMANDS
#define MBEDO_MODBUS_MAX_COMMANDS 8
#endif

#ifndef MBEDO_ESPNOW_MAX_PEERS
#define MBEDO_ESPNOW_MAX_PEERS 12
#endif

#ifndef MBEDO_ESPNOW_QUEUE_SIZE
  #ifdef MBEDO_LOW_MEMORY
    #define MBEDO_ESPNOW_QUEUE_SIZE 4
  #else
    #define MBEDO_ESPNOW_QUEUE_SIZE 6
  #endif
#endif

#ifndef MBEDO_CAN_MAX_SIGNALS
#define MBEDO_CAN_MAX_SIGNALS 16
#endif

#ifndef MBEDO_CAN_MAX_COMMANDS
#define MBEDO_CAN_MAX_COMMANDS 8
#endif

#ifndef MBEDO_DEFAULT_NVS_NAMESPACE
#define MBEDO_DEFAULT_NVS_NAMESPACE "mbedo"
#endif

#ifndef MBEDO_DEFAULT_KEEP_ALIVE
  #if defined(ARDUINO_UNOR4_WIFI) || defined(ARDUINO_ARCH_RENESAS)
    #define MBEDO_DEFAULT_KEEP_ALIVE 0
  #else
    #define MBEDO_DEFAULT_KEEP_ALIVE 1
  #endif
#endif
