#pragma once

#include <vector>

#include "domain/device.hpp"
#include "domain/network.hpp"
#include "domain/power.hpp"
#include "services/storage.hpp"
#include "services/telemetry.hpp"
#include "services/wifi.hpp"

namespace hidrovolt {

struct AppState {
    domain::DeviceIdentity identity;
    services::TelemetryStore& telemetry;
    services::SettingsRepository& settings;
    services::WifiService& wifi;

    // Cópia tirada no boot, para não compartilhar a planta com a task do servidor.
    std::vector<domain::ComponentHealth> hardware;
    bool hardware_simulated = false;

    domain::NetworkStatus network() const { return wifi.status(); }
};

}
