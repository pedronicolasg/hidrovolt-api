#include "services/system.hpp"

#include <cstdint>
#include <cstdio>

#include "config.hpp"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace hidrovolt::services::system {
namespace {

constexpr const char* TAG = "system";

constexpr uint32_t kRebootTaskStack = 2048;

void reboot_task(void* param) {
    const uint32_t delay_ms = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(param));

    vTaskDelay(pdMS_TO_TICKS(delay_ms));
    ESP_LOGW(TAG, "reiniciando por solicitacao da API");
    esp_restart();
}

void read_mac(uint8_t mac[6]) {
    const esp_err_t err = esp_read_mac(mac, ESP_MAC_WIFI_STA);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "nao foi possivel ler o MAC: %s", esp_err_to_name(err));
        for (int i = 0; i < 6; ++i) {
            mac[i] = 0;
        }
    }
}

}  // namespace

uint64_t uptime_ms() {
    const int64_t micros = esp_timer_get_time();
    return micros > 0 ? static_cast<uint64_t>(micros) / 1000 : 0;
}

std::string reset_reason() {
    switch (esp_reset_reason()) {
        case ESP_RST_POWERON:
            return "poweron";
        case ESP_RST_EXT:
            return "external";
        case ESP_RST_SW:
            return "software";
        case ESP_RST_PANIC:
            return "panic";
        case ESP_RST_INT_WDT:
            return "int_wdt";
        case ESP_RST_TASK_WDT:
            return "task_wdt";
        case ESP_RST_WDT:
            return "wdt";
        case ESP_RST_DEEPSLEEP:
            return "deepsleep";
        case ESP_RST_BROWNOUT:
            return "brownout";
        case ESP_RST_SDIO:
            return "sdio";
        default:
            return "unknown";
    }
}

std::string idf_version() {
    return esp_get_idf_version();
}

std::string firmware_version() {
    const esp_app_desc_t* description = esp_app_get_description();
    return description != nullptr ? description->version : "desconhecida";
}

domain::SystemSnapshot snapshot() {
    esp_chip_info_t chip_info{};
    esp_chip_info(&chip_info);

    domain::SystemSnapshot result;
    result.chip = config::kChip;
    result.cores = chip_info.cores;
    result.uptime_s = uptime_ms() / 1000;
    result.heap_free_bytes = esp_get_free_heap_size();
    result.heap_min_free_bytes = esp_get_minimum_free_heap_size();
    result.reset_reason = reset_reason();
    result.idf_version = idf_version();
    result.firmware_version = firmware_version();
    return result;
}

domain::DeviceIdentity device_identity(const std::string& hostname) {
    uint8_t mac[6];
    read_mac(mac);

    char serial[13];
    std::snprintf(serial, sizeof(serial), "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2],
                  mac[3], mac[4], mac[5]);

    char mac_formatted[18];
    std::snprintf(mac_formatted, sizeof(mac_formatted), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0],
                  mac[1], mac[2], mac[3], mac[4], mac[5]);

    domain::DeviceIdentity identity;
    identity.serial = serial;
    identity.mac = mac_formatted;
    identity.hostname = hostname;
    identity.name = "Hidrovolt " + identity.short_id();
    identity.url = "http://" + hostname + ".local/";
    identity.chip = config::kChip;
    identity.firmware_version = firmware_version();
    return identity;
}

void schedule_restart(uint32_t delay_ms) {
    void* param = reinterpret_cast<void*>(static_cast<uintptr_t>(delay_ms));

    if (xTaskCreate(reboot_task, "reboot", kRebootTaskStack, param, tskIDLE_PRIORITY + 1,
                    nullptr) != pdPASS) {
        ESP_LOGE(TAG, "nao foi possivel agendar o reboot");
    }
}

}  // namespace hidrovolt::services::system
