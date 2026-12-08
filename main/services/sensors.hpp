#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "domain/power.hpp"
#include "domain/telemetry.hpp"
#include "hal/battery.hpp"
#include "hal/buck_converter.hpp"
#include "hal/charging_module.hpp"
#include "hal/current_sensor.hpp"
#include "hal/hardware_config.hpp"
#include "hal/solar_panel.hpp"
#include "hal/voltage_sensor.hpp"

namespace hidrovolt::services {

class PowerPlant : public domain::SensorPort {
public:
    explicit PowerPlant(const hal::HardwareConfig& cfg);

    esp_err_t begin();

    std::optional<domain::Reading> sample(uint64_t uptime_ms) override;

    std::vector<domain::ComponentHealth> health() const;

    bool simulated() const { return false; }

private:
    hal::VoltageSensor voltage_;
    hal::CurrentSensor current_;
    hal::Battery battery_;
    hal::SolarPanel panel_;
    hal::BuckConverter buck_;
    hal::ChargingModule charger_;
};

class SimulatedPlant : public domain::SensorPort {
public:
    explicit SimulatedPlant(const hal::HardwareConfig& cfg);

    std::optional<domain::Reading> sample(uint64_t uptime_ms) override;
    std::vector<domain::ComponentHealth> health() const;

private:
    hal::Battery battery_;
    hal::SolarPanel panel_;
    hal::ChargingModule charger_;
};

std::unique_ptr<domain::SensorPort> make_plant(const hal::HardwareConfig& cfg,
                                               std::vector<domain::ComponentHealth>* health_out);

}
