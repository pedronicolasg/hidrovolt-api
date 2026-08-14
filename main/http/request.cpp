#include "http/request.hpp"

#include <algorithm>
#include <cstdlib>
#include <vector>

namespace hidrovolt::http::request {
namespace {

constexpr std::size_t kMaxQueryLength = 256;

}

Result<std::string> read_body(httpd_req_t* request, std::size_t max_bytes) {
    const std::size_t total = static_cast<std::size_t>(request->content_len);

    if (total > max_bytes) {
        return ApiError::payload_too_large(max_bytes);
    }

    std::string body;
    body.resize(total);

    std::size_t received = 0;
    while (received < total) {
        const int chunk =
            httpd_req_recv(request, body.data() + received, static_cast<size_t>(total - received));

        if (chunk == HTTPD_SOCK_ERR_TIMEOUT) {
            continue;
        }
        if (chunk <= 0) {
            return ApiError::internal("conexao interrompida ao ler o corpo");
        }

        received += static_cast<std::size_t>(chunk);
    }

    return body;
}

std::optional<std::string> header(httpd_req_t* request, const char* name) {
    const size_t length = httpd_req_get_hdr_value_len(request, name);
    if (length == 0) {
        return std::nullopt;
    }

    std::vector<char> buffer(length + 1);
    if (httpd_req_get_hdr_value_str(request, name, buffer.data(), buffer.size()) != ESP_OK) {
        return std::nullopt;
    }

    return std::string(buffer.data());
}

std::optional<std::string> query_param(httpd_req_t* request, const char* key) {
    const size_t length = httpd_req_get_url_query_len(request);
    if (length == 0 || length > kMaxQueryLength) {
        return std::nullopt;
    }

    std::vector<char> query(length + 1);
    if (httpd_req_get_url_query_str(request, query.data(), query.size()) != ESP_OK) {
        return std::nullopt;
    }

    char value[32];
    if (httpd_query_key_value(query.data(), key, value, sizeof(value)) != ESP_OK) {
        return std::nullopt;
    }

    return std::string(value);
}

std::size_t query_size(httpd_req_t* request, const char* key, std::size_t fallback,
                       std::size_t max) {
    const auto raw = query_param(request, key);
    if (!raw.has_value()) {
        return std::clamp<std::size_t>(fallback, 1, max);
    }

    const unsigned long parsed = std::strtoul(raw->c_str(), nullptr, 10);

    return std::clamp<std::size_t>(static_cast<std::size_t>(parsed), 1, max);
}

}  // namespace hidrovolt::http::request
