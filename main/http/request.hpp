#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "error.hpp"
#include "esp_http_server.h"

namespace hidrovolt::http::request {

Result<std::string> read_body(httpd_req_t* request, std::size_t max_bytes);

std::optional<std::string> header(httpd_req_t* request, const char* name);
std::optional<std::string> query_param(httpd_req_t* request, const char* key);

std::size_t query_size(httpd_req_t* request, const char* key, std::size_t fallback,
                       std::size_t max);

}  // namespace hidrovolt::http::request
