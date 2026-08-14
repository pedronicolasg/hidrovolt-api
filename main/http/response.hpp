#pragma once

#include <string>
#include <utility>

#include "error.hpp"
#include "esp_err.h"
#include "esp_http_server.h"

namespace hidrovolt::http {

struct Payload {
    int status = 200;
    std::string body;

    static Payload ok(std::string body) { return Payload{200, std::move(body)}; }

    static Payload accepted(std::string body) { return Payload{202, std::move(body)}; }

    static Payload empty() { return Payload{200, "{}"}; }
};

Payload error_payload(const ApiError& error);

esp_err_t finish(httpd_req_t* request, Result<Payload> result);

template <typename Handler>
esp_err_t dispatch(httpd_req_t* request, Handler&& handler) {
    return finish(request, handler(request));
}

}  // namespace hidrovolt::http
