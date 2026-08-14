#pragma once

#include <cstdint>
#include <optional>

#include "domain/telemetry.hpp"

namespace hidrovolt::services {

class SimulatedSensor : public domain::SensorPort {
public:
    std::optional<domain::Reading> sample(uint64_t uptime_ms) override;

private:
    uint32_t tick_ = 0;
};

}  // namespace hidrovolt::services
