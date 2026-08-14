#include <cinttypes>

#include "app.hpp"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace {

constexpr const char* TAG = "main";
constexpr uint32_t kRebootDelayMs = 5000;

}  // namespace

extern "C" void app_main(void) {
    const esp_err_t err = hidrovolt::app::run();

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "falha fatal no boot (%s); reiniciando em %" PRIu32 " ms",
                 esp_err_to_name(err), kRebootDelayMs);
        vTaskDelay(pdMS_TO_TICKS(kRebootDelayMs));
        esp_restart();
    }

    ESP_LOGI(TAG, "boot concluido; a task principal encerra e o sistema segue nas demais");
}
