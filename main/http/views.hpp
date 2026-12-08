#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "domain/device.hpp"
#include "domain/telemetry.hpp"
#include "state.hpp"

namespace hidrovolt::http::views {

std::string health(const AppState& state);

std::string device(const AppState& state);

std::string system(const domain::SystemSnapshot& snapshot);

std::string telemetry(const std::optional<domain::Reading>& reading, std::size_t samples_stored);

std::string history(const std::vector<domain::Reading>& readings);

std::string config(const AppState& state);

std::string hardware(const AppState& state);

std::string ack(const std::string& message);

}
