#pragma once

/**
 * Compile-time overridable defaults for MbedoConnect.
 * Enterprise / self-hosted users can define MBEDO_SERVER_URL before #include <MbedoConnect.h>.
 */
#ifndef MBEDO_DEFAULT_SERVER_URL
#define MBEDO_DEFAULT_SERVER_URL "https://connect.mbedo.in/api/v1/telemetry"
#endif

#ifndef MBEDO_DEFAULT_COMMANDS_URL
#define MBEDO_DEFAULT_COMMANDS_URL "https://connect.mbedo.in/api/v1/commands/pending"
#endif

#ifndef MBEDO_MAX_COMMAND_HANDLERS
#define MBEDO_MAX_COMMAND_HANDLERS 16
#endif

#ifndef MBEDO_DEFAULT_NVS_NAMESPACE
#define MBEDO_DEFAULT_NVS_NAMESPACE "mbedo"
#endif
