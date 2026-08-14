#include "http/server.hpp"

#include <cstdint>

#include "config.hpp"
#include "esp_log.h"

namespace hidrovolt::http {
namespace {

constexpr const char* TAG = "server";

constexpr uint16_t kMaxUriHandlers = 16;
constexpr uint32_t kStackSize = 6144;

}  // namespace

esp_err_t start_server(httpd_handle_t* out) {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    config.server_port = hidrovolt::config::kHttpPort;
    config.max_uri_handlers = kMaxUriHandlers;
    config.stack_size = kStackSize;

    config.uri_match_fn = httpd_uri_match_wildcard;

    config.lru_purge_enable = true;

    const esp_err_t err = httpd_start(out, &config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "falha ao subir na porta %u: %s", config.server_port, esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "escutando na porta %u", config.server_port);
    return ESP_OK;
}

}  // namespace hidrovolt::http
