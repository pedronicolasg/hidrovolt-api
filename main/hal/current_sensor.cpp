#include "hal/current_sensor.hpp"

#include "esp_log.h"

namespace hidrovolt::hal {
namespace {
constexpr const char* TAG = "current";
}

CurrentSensor::CurrentSensor(const CurrentSensorConfig& cfg)
    : AnalogSensor(cfg.gpio, cfg.samples),
      mv_per_amp_(cfg.mv_per_amp),
      zero_mv_(cfg.zero_mv),
      divider_ratio_(cfg.divider_ratio),
      auto_zero_(cfg.auto_zero) {}

esp_err_t CurrentSensor::begin() {
    const esp_err_t err = AnalogSensor::begin();
    if (err != ESP_OK) {
        return err;
    }

    if (auto_zero_) {
        calibrate_zero();
    }

    return ESP_OK;
}

esp_err_t CurrentSensor::calibrate_zero() {
    const auto pin_volts = read_pin_volts();
    if (!pin_volts.has_value()) {
        ESP_LOGW(TAG, "auto-zero falhou; mantendo %.0f mV", zero_mv_);
        return ESP_FAIL;
    }

    zero_mv_ = *pin_volts * 1000.0f * divider_ratio_;
    ESP_LOGI(TAG, "auto-zero: corrente nula em %.0f mV", zero_mv_);
    return ESP_OK;
}

std::optional<float> CurrentSensor::read_amps() {
    const auto pin_volts = read_pin_volts();
    if (!pin_volts.has_value()) {
        return std::nullopt;
    }

    const float sensor_mv = *pin_volts * 1000.0f * divider_ratio_;
    return (sensor_mv - zero_mv_) / mv_per_amp_;
}

}
