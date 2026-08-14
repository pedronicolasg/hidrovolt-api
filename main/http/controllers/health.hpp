#pragma once

#include "error.hpp"
#include "http/response.hpp"
#include "state.hpp"

namespace hidrovolt::http::controllers::health {

Result<Payload> show(const AppState& state);

}
