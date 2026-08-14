#pragma once

#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include "config.hpp"
#include "domain/telemetry.hpp"

namespace hidrovolt::services {

class TelemetryStore {
public:
    explicit TelemetryStore(std::size_t capacity = config::kTelemetryHistory);

    void record(const domain::Reading& reading);

    std::optional<domain::Reading> latest() const;

    std::vector<domain::Reading> history(std::size_t limit) const;

    std::size_t sample_count() const;

private:
    std::vector<domain::Reading> buffer_;
    std::size_t capacity_;
    std::size_t count_ = 0;
    std::size_t next_ = 0;

    mutable std::mutex mutex_;
};

bool start_sampler(TelemetryStore& store, std::unique_ptr<domain::SensorPort> sensor,
                   uint32_t interval_ms);

}  // namespace hidrovolt::services
