#include "app.hpp"

#include <memory>
#include <vector>

#include "config.hpp"
#include "domain/power.hpp"
#include "esp_log.h"
#include "hal/hardware_config.hpp"
#include "http/router.hpp"
#include "http/server.hpp"
#include "nvs_flash.h"
#include "services/mdns.hpp"
#include "services/sensors.hpp"
#include "services/storage.hpp"
#include "services/system.hpp"
#include "services/telemetry.hpp"
#include "services/wifi.hpp"
#include "state.hpp"

namespace hidrovolt::app {
namespace {

constexpr const char* TAG = "app";

esp_err_t init_nvs() {
    esp_err_t err = nvs_flash_init();

    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS precisa ser reinicializada (%s)", esp_err_to_name(err));
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }

    return err;
}

}

esp_err_t run() {
    esp_err_t err = init_nvs();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS indisponível: %s", esp_err_to_name(err));
        return err;
    }

    static services::SettingsRepository settings;
    static services::WifiService wifi;
    static services::TelemetryStore telemetry;

    err = settings.open();
    if (err != ESP_OK) {
        return err;
    }

    const auto identity = services::system::device_identity(settings.hostname());

    ESP_LOGI(TAG, "%s | chip %s | fw %s | idf %s", identity.name.c_str(), identity.chip.c_str(),
             identity.firmware_version.c_str(), services::system::idf_version().c_str());

    err = wifi.start(settings.wifi_credentials(), identity.hostname, identity.short_id());
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nenhum modo de rede subiu: %s", esp_err_to_name(err));
        return err;
    }

    if (services::mdns::start(identity) != ESP_OK) {
        ESP_LOGW(TAG, "mDNS indisponível; use o IP para acessar o aparelho");
    }

    static const hal::HardwareConfig hardware_cfg;
    static std::vector<domain::ComponentHealth> hardware_health;

    auto plant = services::make_plant(hardware_cfg, &hardware_health);

    for (const auto& c : hardware_health) {
        if (c.ready) {
            ESP_LOGI(TAG, "  %-16s %s", c.name.c_str(), c.status.c_str());
        } else {
            ESP_LOGE(TAG, "  %-16s FORA: %s", c.name.c_str(), c.status.c_str());
        }
    }

    if (!services::start_sampler(telemetry, std::move(plant), config::kTelemetryIntervalMs)) {
        ESP_LOGE(TAG, "a amostragem não iniciou; a API sobe sem telemetria");
    }

    static AppState state{identity, telemetry,       settings,
                          wifi,     hardware_health, hardware_cfg.simulated};

    httpd_handle_t server = nullptr;
    err = http::start_server(&server);
    if (err != ESP_OK) {
        return err;
    }

    err = http::router::register_routes(server, &state);
    if (err != ESP_OK) {
        return err;
    }

    ESP_LOGI(TAG, "API no ar em %s e em http://%s/", identity.url.c_str(),
             wifi.status().ip.c_str());

    return ESP_OK;
}

}
