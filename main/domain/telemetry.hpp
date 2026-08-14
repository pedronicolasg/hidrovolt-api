#pragma once

#include <cstdint>
#include <optional>

namespace hidrovolt::domain {

struct Reading {
    uint64_t uptime_ms;
    float flow_lpm;
    float pressure_bar;
    float voltage_v;
    float current_a;
    float power_w;
};

class SensorPort {
public:
    virtual ~SensorPort() = default;
    virtual std::optional<Reading> sample(uint64_t uptime_ms) = 0;
};

}  // namespace hidrovolt::domain
