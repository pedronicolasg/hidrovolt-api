#pragma once

#include "error.hpp"
#include "esp_http_server.h"
#include "http/response.hpp"
#include "state.hpp"

namespace hidrovolt::http::controllers::telemetry {

Result<Payload> latest(const AppState& state);
Result<Payload> history(const AppState& state, httpd_req_t* request);

}  // namespace hidrovolt::http::controllers::telemetry
