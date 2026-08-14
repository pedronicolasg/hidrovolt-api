#include "services/mdns.hpp"

#include "config.hpp"
#include "esp_log.h"
#include "mdns.h"

namespace hidrovolt::services::mdns {
namespace {

constexpr const char* TAG = "mdns";

}

esp_err_t start(const domain::DeviceIdentity& identity) {
    esp_err_t err = mdns_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "falha ao inicializar: %s", esp_err_to_name(err));
        return err;
    }

    err = mdns_hostname_set(identity.hostname.c_str());
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "falha ao definir o hostname: %s", esp_err_to_name(err));
        return err;
    }

    mdns_instance_name_set(identity.name.c_str());

    mdns_txt_item_t txt[] = {
        {"path", "/api/v1"},
        {"fw", identity.firmware_version.c_str()},
        {"chip", identity.chip.c_str()},
        {"serial", identity.serial.c_str()},
    };

    err = mdns_service_add(nullptr, "_http", "_tcp", config::kHttpPort, txt,
                           sizeof(txt) / sizeof(txt[0]));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "falha ao anunciar _http._tcp: %s", esp_err_to_name(err));
        return err;
    }

    ESP_LOGI(TAG, "ativo em %s", identity.url.c_str());
    return ESP_OK;
}

}  // namespace hidrovolt::services::mdns
