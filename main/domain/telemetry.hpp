#pragma once

#include <cstdint>
#include <optional>

#include "domain/power.hpp"

namespace hidrovolt::domain {

// Tipo trivial de propósito: é copiado direto para o buffer circular. Um std::string
// aqui mudaria o custo de RAM do histórico inteiro.
// Quando um campo `_valid` é falso, o valor correspondente sai como null na API.
struct Reading {
    uint64_t uptime_ms;

    float battery_voltage_v;
    bool voltage_valid;

    float solar_current_a;
    bool current_valid;

    float solar_power_w;
    float battery_soc_pct;
    float autonomy_h;
    bool charging;
    ChargeStage charge_stage;
};

class SensorPort {
public:
    virtual ~SensorPort() = default;

    virtual std::optional<Reading> sample(uint64_t uptime_ms) = 0;
};

}
