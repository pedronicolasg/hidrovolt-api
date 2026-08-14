#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

namespace hidrovolt::http {

esp_err_t start_server(httpd_handle_t* out);

}
