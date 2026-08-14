#pragma once

#include "domain/device.hpp"
#include "domain/network.hpp"
#include "services/storage.hpp"
#include "services/telemetry.hpp"
#include "services/wifi.hpp"

namespace hidrovolt {

struct AppState {
    domain::DeviceIdentity identity;
    services::TelemetryStore& telemetry;
    services::SettingsRepository& settings;
    services::WifiService& wifi;

    domain::NetworkStatus network() const { return wifi.status(); }
};

}  // namespace hidrovolt
