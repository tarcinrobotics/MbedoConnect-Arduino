#pragma once

/**
 * Compile-time overridable defaults for MbedoConnect.
 * Enterprise / self-hosted users can define overrides before #include <MbedoConnect.h>.
 */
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
#define MBEDO_PUSH_QUEUE_SIZE 4
#endif

#ifndef MBEDO_OFFLINE_QUEUE_SIZE
#define MBEDO_OFFLINE_QUEUE_SIZE 8
#endif

#ifndef MBEDO_MAX_COMMAND_HANDLERS
#define MBEDO_MAX_COMMAND_HANDLERS 16
#endif

#ifndef MBEDO_MAX_ADAPTERS
#define MBEDO_MAX_ADAPTERS 8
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
#define MBEDO_ESPNOW_QUEUE_SIZE 6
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
