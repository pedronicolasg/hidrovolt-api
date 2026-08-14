#include "http/middleware.hpp"

#include <string>

#include "config.hpp"
#include "http/request.hpp"

namespace hidrovolt::http::middleware {

std::optional<ApiError> require_api_key(httpd_req_t* request) {
    const std::string expected = config::kApiKey;

    if (expected.empty()) {
        return std::nullopt;
    }

    const auto provided = request::header(request, "X-Api-Key");
    if (!provided.has_value() || *provided != expected) {
        return ApiError::unauthorized();
    }

    return std::nullopt;
}

}  // namespace hidrovolt::http::middleware
