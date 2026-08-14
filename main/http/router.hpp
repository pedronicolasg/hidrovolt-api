#pragma once

#include "esp_err.h"
#include "esp_http_server.h"
#include "state.hpp"

namespace hidrovolt::http::router {

esp_err_t register_routes(httpd_handle_t server, AppState* state);

}
