#pragma once

#include <cstdint>
#include <string>

#include "domain/device.hpp"

namespace hidrovolt::services::system {

uint64_t uptime_ms();

domain::SystemSnapshot snapshot();

std::string reset_reason();
std::string idf_version();
std::string firmware_version();

domain::DeviceIdentity device_identity(const std::string& hostname);

void schedule_restart(uint32_t delay_ms);

}  // namespace hidrovolt::services::system
