#include "services/sensors.hpp"

#include <cmath>

namespace hidrovolt::services {
namespace {

float oscillate(float base, float amplitude, uint32_t tick, float period) {
    const float phase = static_cast<float>(tick) / period;
    return base + amplitude * std::sin(phase);
}

}  // namespace

std::optional<domain::Reading> SimulatedSensor::sample(uint64_t uptime_ms) {
    ++tick_;

    domain::Reading reading{};
    reading.uptime_ms = uptime_ms;
    reading.flow_lpm = oscillate(12.0f, 2.5f, tick_, 7.0f);
    reading.pressure_bar = oscillate(2.4f, 0.35f, tick_, 11.0f);
    reading.voltage_v = oscillate(220.0f, 3.0f, tick_, 5.0f);
    reading.current_a = oscillate(4.2f, 0.6f, tick_, 9.0f);

    reading.power_w = reading.voltage_v * reading.current_a;

    return reading;
}

}  // namespace hidrovolt::services
