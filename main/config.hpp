#pragma once

#include <cstdint>

#include "sdkconfig.h"

namespace hidrovolt::config {

inline constexpr const char* kDefaultHostname = CONFIG_HV_HOSTNAME;
inline constexpr const char* kWifiSsid = CONFIG_HV_WIFI_SSID;
inline constexpr const char* kWifiPassword = CONFIG_HV_WIFI_PASSWORD;

inline constexpr const char* kApiKey = CONFIG_HV_API_KEY;
inline constexpr const char* kSetupApSsid = "Hidrovolt-Setup";
inline constexpr const char* kSetupApPassword = CONFIG_HV_AP_PASSWORD;

inline constexpr uint16_t kHttpPort = CONFIG_HV_HTTP_PORT;

inline constexpr const char* kNvsNamespace = "hidrovolt";

inline constexpr uint32_t kTelemetryIntervalMs = CONFIG_HV_TELEMETRY_INTERVAL_MS;
inline constexpr std::size_t kTelemetryHistory = CONFIG_HV_TELEMETRY_HISTORY;

inline constexpr const char* kChip = CONFIG_IDF_TARGET;

}  // namespace hidrovolt::config
