#include "http/controllers/settings.hpp"

#include <memory>

#include "cJSON.h"
#include "esp_log.h"
#include "http/middleware.hpp"
#include "http/request.hpp"
#include "http/views.hpp"
#include "services/storage.hpp"

namespace hidrovolt::http::controllers::settings {
namespace {

constexpr const char* TAG = "settings";

constexpr std::size_t kMaxBody = 512;

struct JsonDeleter {
    void operator()(cJSON* node) const { cJSON_Delete(node); }
};
using JsonPtr = std::unique_ptr<cJSON, JsonDeleter>;

Result<std::string> string_field(const cJSON* root, const char* name, bool required) {
    const cJSON* node = cJSON_GetObjectItemCaseSensitive(root, name);

    if (node == nullptr || cJSON_IsNull(node)) {
        if (required) {
            return ApiError::bad_request(std::string("campo '") + name + "' e obrigatorio");
        }
        return std::string();
    }

    if (!cJSON_IsString(node) || node->valuestring == nullptr) {
        return ApiError::bad_request(std::string("campo '") + name + "' precisa ser texto");
    }

    return std::string(node->valuestring);
}

Result<JsonPtr> parse_body(httpd_req_t* request) {
    if (const auto denied = middleware::require_api_key(request)) {
        return *denied;
    }

    auto body = request::read_body(request, kMaxBody);
    if (!body.ok()) {
        return body.error();
    }

    JsonPtr root(cJSON_Parse(body.value().c_str()));
    if (!root) {
        return ApiError::bad_request("json invalido");
    }

    return root;
}

}  // namespace

Result<Payload> show(const AppState& state) {
    return Payload::ok(views::config(state));
}

Result<Payload> update_wifi(AppState& state, httpd_req_t* request) {
    auto parsed = parse_body(request);
    if (!parsed.ok()) {
        return parsed.error();
    }

    auto ssid = string_field(parsed.value().get(), "ssid", true);
    if (!ssid.ok()) {
        return ssid.error();
    }

    auto password = string_field(parsed.value().get(), "password", false);
    if (!password.ok()) {
        return password.error();
    }

    domain::WifiCredentials credentials;
    credentials.ssid = ssid.value();
    credentials.password = password.value();

    if (const auto invalid = credentials.validate()) {
        return ApiError::bad_request(*invalid);
    }

    if (state.settings.save_wifi_credentials(credentials) != ESP_OK) {
        return ApiError::internal("nao foi possivel gravar as credenciais");
    }

    ESP_LOGI(TAG, "credenciais atualizadas para '%s'", credentials.ssid.c_str());

    return Payload::accepted(views::ack("credenciais salvas; reinicie o dispositivo para aplicar"));
}

Result<Payload> update_device(AppState& state, httpd_req_t* request) {
    auto parsed = parse_body(request);
    if (!parsed.ok()) {
        return parsed.error();
    }

    auto raw = string_field(parsed.value().get(), "hostname", true);
    if (!raw.ok()) {
        return raw.error();
    }

    const auto hostname = services::sanitize_hostname(raw.value());
    if (!hostname.has_value()) {
        return ApiError::bad_request(
            "hostname deve ter ate 32 caracteres alfanumericos ou hifen, sem hifen nas pontas");
    }

    if (state.settings.set_hostname(*hostname) != ESP_OK) {
        return ApiError::internal("nao foi possivel gravar o hostname");
    }

    ESP_LOGI(TAG, "hostname mDNS atualizado para '%s'", hostname->c_str());

    return Payload::accepted(
        views::ack("hostname salvo; apos reiniciar o dispositivo respondera "
                   "em http://" +
                   *hostname + ".local"));
}

}  // namespace hidrovolt::http::controllers::settings
