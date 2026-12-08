#include "services/sensors.hpp"

#include <cmath>
#include <limits>

#include "esp_log.h"

namespace hidrovolt::services {
namespace {

constexpr const char* TAG = "plant";

domain::ComponentHealth snapshot(const hal::Component& c, int gpio = -1, int adc_unit = 0) {
    domain::ComponentHealth h;
    h.name = c.name();
    h.ready = c.ready();
    h.status = c.status();
    h.gpio = gpio;
    h.adc_unit = adc_unit;
    return h;
}

float oscillate(float base, float amp, float t, float period) {
    return base + amp * std::sin(t / period);
}

}

PowerPlant::PowerPlant(const hal::HardwareConfig& cfg)
    : voltage_(cfg.voltage),
      current_(cfg.current),
      battery_(cfg.battery),
      panel_(cfg.panel),
      buck_(cfg.buck),
      charger_(cfg.charger) {}

esp_err_t PowerPlant::begin() {
    voltage_.begin();
    current_.begin();
    battery_.begin();
    panel_.begin();
    buck_.begin();
    charger_.begin();

    if (!voltage_.ready()) {
        ESP_LOGE(TAG, "sensor de tensão fora: %s", voltage_.status().c_str());
    }
    if (!current_.ready()) {
        ESP_LOGE(TAG, "sensor de corrente fora: %s", current_.status().c_str());
    }

    return ESP_OK;
}

std::optional<domain::Reading> PowerPlant::sample(uint64_t uptime_ms) {
    const auto volts = voltage_.read_volts();
    const auto amps = current_.read_amps();

    domain::Reading r{};
    r.uptime_ms = uptime_ms;

    r.voltage_valid = volts.has_value();
    r.battery_voltage_v = volts.value_or(0.0f);

    r.current_valid = amps.has_value();
    r.solar_current_a = amps.value_or(0.0f);

    if (!r.voltage_valid) {
        r.autonomy_h = std::numeric_limits<float>::infinity();
        r.charge_stage = domain::ChargeStage::kIdle;
        return r;
    }

    r.battery_soc_pct = battery_.soc_from_voltage(r.battery_voltage_v);

    if (r.current_valid) {
        r.solar_power_w = panel_.power_w(r.solar_current_a, r.battery_voltage_v);
        r.charge_stage = charger_.stage(r.battery_voltage_v, r.solar_current_a);
        r.charging = charger_.charging(r.battery_voltage_v, r.solar_current_a);
    } else {
        r.charge_stage = domain::ChargeStage::kIdle;
    }

    // Não há sensor de consumo, então a planta real não consegue estimar autonomia.
    r.autonomy_h = r.charging ? std::numeric_limits<float>::infinity()
                              : battery_.autonomy_hours(r.battery_soc_pct, 0.0f);

    return r;
}

std::vector<domain::ComponentHealth> PowerPlant::health() const {
    return {
        snapshot(panel_),   snapshot(current_, current_.gpio(), current_.adc_unit()),
        snapshot(buck_),    snapshot(charger_),
        snapshot(battery_), snapshot(voltage_, voltage_.gpio(), voltage_.adc_unit()),
    };
}

SimulatedPlant::SimulatedPlant(const hal::HardwareConfig& cfg)
    : battery_(cfg.battery), panel_(cfg.panel), charger_(cfg.charger) {
    battery_.begin();
    panel_.begin();
    charger_.begin();
}

std::optional<domain::Reading> SimulatedPlant::sample(uint64_t uptime_ms) {
    // Um ciclo de 4 minutos representa o dia inteiro.
    const float t = static_cast<float>(uptime_ms) / 1000.0f;
    const float phase = std::fmod(t, 240.0f) / 240.0f;

    domain::Reading r{};
    r.uptime_ms = uptime_ms;
    r.voltage_valid = true;
    r.current_valid = true;

    if (phase < 0.55f) {
        const float p = phase / 0.55f;
        r.battery_voltage_v = 13.15f + 1.0f * std::sin(3.14159f * p);
        r.solar_current_a = oscillate(2.6f, 0.6f, t, 11.0f);
    } else {
        const float p = (phase - 0.55f) / 0.45f;
        r.battery_voltage_v = 12.72f - 0.8f * p;
        r.solar_current_a = 0.0f;
    }

    r.battery_soc_pct = battery_.soc_from_voltage(r.battery_voltage_v);
    r.solar_power_w = panel_.power_w(r.solar_current_a, r.battery_voltage_v);
    r.charge_stage = charger_.stage(r.battery_voltage_v, r.solar_current_a);
    r.charging = charger_.charging(r.battery_voltage_v, r.solar_current_a);
    r.autonomy_h = r.charging ? std::numeric_limits<float>::infinity()
                              : battery_.autonomy_hours(r.battery_soc_pct, 1.2f);

    return r;
}

std::vector<domain::ComponentHealth> SimulatedPlant::health() const {
    return {snapshot(panel_), snapshot(charger_), snapshot(battery_)};
}

std::unique_ptr<domain::SensorPort> make_plant(const hal::HardwareConfig& cfg,
                                               std::vector<domain::ComponentHealth>* health_out) {
    if (cfg.simulated) {
        ESP_LOGW(TAG, "modo simulado ativo: nenhum pino será lido");
        auto plant = std::make_unique<SimulatedPlant>(cfg);
        if (health_out != nullptr) {
            *health_out = plant->health();
        }
        return plant;
    }

    auto plant = std::make_unique<PowerPlant>(cfg);
    plant->begin();
    if (health_out != nullptr) {
        *health_out = plant->health();
    }
    return plant;
}

}
