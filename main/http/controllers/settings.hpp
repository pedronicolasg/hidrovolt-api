#pragma once

#include "error.hpp"
#include "esp_http_server.h"
#include "http/response.hpp"
#include "state.hpp"

namespace hidrovolt::http::controllers::settings {

Result<Payload> show(const AppState& state);

Result<Payload> update_wifi(AppState& state, httpd_req_t* request);

Result<Payload> update_device(AppState& state, httpd_req_t* request);

}  // namespace hidrovolt::http::controllers::settings
