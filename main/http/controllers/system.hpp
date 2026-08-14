#pragma once

#include "error.hpp"
#include "esp_http_server.h"
#include "http/response.hpp"

namespace hidrovolt::http::controllers::system {

Result<Payload> show();

Result<Payload> reboot(httpd_req_t* request);

}  // namespace hidrovolt::http::controllers::system
