#include "http/response.hpp"

#include "cJSON.h"
#include "esp_log.h"

namespace hidrovolt::http {
namespace {

constexpr const char* TAG = "http";

const char* status_line(int status) {
    switch (status) {
        case 200:
            return "200 OK";
        case 202:
            return "202 Accepted";
        case 400:
            return "400 Bad Request";
        case 401:
            return "401 Unauthorized";
        case 404:
            return "404 Not Found";
        case 413:
            return "413 Payload Too Large";
        default:
            return "500 Internal Server Error";
    }
}

const char* method_name(int method) {
    switch (method) {
        case HTTP_GET:
            return "GET";
        case HTTP_POST:
            return "POST";
        case HTTP_PUT:
            return "PUT";
        case HTTP_DELETE:
            return "DELETE";
        case HTTP_OPTIONS:
            return "OPTIONS";
        default:
            return "?";
    }
}

void apply_headers(httpd_req_t* request) {
    httpd_resp_set_type(request, "application/json; charset=utf-8");

    httpd_resp_set_hdr(request, "Cache-Control", "no-store");

    httpd_resp_set_hdr(request, "Access-Control-Allow-Origin", "*");
    httpd_resp_set_hdr(request, "Access-Control-Allow-Methods", "GET, POST, PUT, OPTIONS");
    httpd_resp_set_hdr(request, "Access-Control-Allow-Headers", "Content-Type, X-Api-Key");
}

}  // namespace

Payload error_payload(const ApiError& error) {
    cJSON* root = cJSON_CreateObject();
    cJSON* body = cJSON_CreateObject();

    if (root == nullptr || body == nullptr) {
        cJSON_Delete(root);
        cJSON_Delete(body);
        return Payload{error.status(),
                       R"({"error":{"code":"internal_error","message":"sem memoria"}})"};
    }

    cJSON_AddStringToObject(body, "code", error.code());
    cJSON_AddStringToObject(body, "message", error.message().c_str());
    cJSON_AddItemToObject(root, "error", body);

    char* text = cJSON_PrintUnformatted(root);
    Payload payload{error.status(), text != nullptr ? text : "{}"};

    cJSON_free(text);
    cJSON_Delete(root);

    return payload;
}

esp_err_t finish(httpd_req_t* request, Result<Payload> result) {
    Payload payload = result.ok() ? std::move(result.value()) : error_payload(result.error());

    if (!result.ok()) {
        ESP_LOGW(TAG, "%s %s -> %d: %s", method_name(request->method), request->uri, payload.status,
                 result.error().message().c_str());
    } else {
        ESP_LOGI(TAG, "%s %s -> %d", method_name(request->method), request->uri, payload.status);
    }

    httpd_resp_set_status(request, status_line(payload.status));
    apply_headers(request);

    return httpd_resp_send(request, payload.body.data(), payload.body.size());
}

}  // namespace hidrovolt::http
