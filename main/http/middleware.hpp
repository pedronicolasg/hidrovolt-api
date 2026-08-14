#pragma once

#include <optional>

#include "error.hpp"
#include "esp_http_server.h"

namespace hidrovolt::http::middleware {

std::optional<ApiError> require_api_key(httpd_req_t* request);

}
