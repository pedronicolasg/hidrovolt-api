#include "hal/analog_sensor.hpp"

#include <cstdio>

#include "esp_adc/adc_cali_scheme.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "soc/soc_caps.h"

namespace hidrovolt::hal {
namespace {

constexpr const char* TAG = "analog";

// O IDF 5.2 renomeou a atenuação de 11 dB para 12 dB.
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 2, 0)
constexpr adc_atten_t kAtten = ADC_ATTEN_DB_12;
#else
constexpr adc_atten_t kAtten = ADC_ATTEN_DB_11;
#endif

// Cada unidade de ADC só pode ser aberta uma vez, então os sensores compartilham o handle.
adc_oneshot_unit_handle_t g_units[2] = {nullptr, nullptr};

esp_err_t shared_unit(adc_unit_t unit, adc_oneshot_unit_handle_t* out) {
    const int slot = (unit == ADC_UNIT_1) ? 0 : 1;

    if (g_units[slot] == nullptr) {
        adc_oneshot_unit_init_cfg_t cfg = {};
        cfg.unit_id = unit;
        cfg.ulp_mode = ADC_ULP_MODE_DISABLE;

        const esp_err_t err = adc_oneshot_new_unit(&cfg, &g_units[slot]);
        if (err != ESP_OK) {
            g_units[slot] = nullptr;
            return err;
        }
    }

    *out = g_units[slot];
    return ESP_OK;
}

bool create_calibration(adc_unit_t unit, adc_channel_t channel, adc_cali_handle_t* out) {
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
    adc_cali_curve_fitting_config_t cfg = {};
    cfg.unit_id = unit;
    cfg.chan = channel;
    cfg.atten = kAtten;
    cfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    return adc_cali_create_scheme_curve_fitting(&cfg, out) == ESP_OK;
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
    (void)channel;
    adc_cali_line_fitting_config_t cfg = {};
    cfg.unit_id = unit;
    cfg.atten = kAtten;
    cfg.bitwidth = ADC_BITWIDTH_DEFAULT;
    return adc_cali_create_scheme_line_fitting(&cfg, out) == ESP_OK;
#else
    (void)unit;
    (void)channel;
    (void)out;
    return false;
#endif
}

}

AnalogSensor::AnalogSensor(int gpio, int samples)
    : gpio_(gpio), samples_(samples < 1 ? 1 : samples) {}

AnalogSensor::~AnalogSensor() {
    if (cali_ != nullptr) {
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
        adc_cali_delete_scheme_curve_fitting(cali_);
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
        adc_cali_delete_scheme_line_fitting(cali_);
#endif
    }
}

int AnalogSensor::adc_unit() const {
    if (!configured_) {
        return 0;
    }
    return unit_ == ADC_UNIT_1 ? 1 : 2;
}

esp_err_t AnalogSensor::begin() {
    char detail[128];

    esp_err_t err = adc_oneshot_io_to_channel(gpio_, &unit_, &channel_);
    if (err != ESP_OK) {
        std::snprintf(detail, sizeof(detail), "GPIO%d não tem ADC neste chip", gpio_);
        ESP_LOGE(TAG, "%s: %s", name(), detail);
        set_failed(detail);
        return err;
    }

    configured_ = true;

// No ESP32 clássico o Wi-Fi toma o ADC2 e não há contorno por software.
#if CONFIG_IDF_TARGET_ESP32

    if (unit_ == ADC_UNIT_2) {
        blocked_by_wifi_ = true;
        std::snprintf(detail, sizeof(detail),
                      "GPIO%d está no ADC2, bloqueado pelo Wi-Fi; use GPIO32-39 (ADC1)", gpio_);
        ESP_LOGE(TAG, "%s: %s", name(), detail);
        set_failed(detail);
        return ESP_ERR_NOT_SUPPORTED;
    }
#endif

    err = shared_unit(unit_, &unit_handle_);
    if (err != ESP_OK) {
        std::snprintf(detail, sizeof(detail), "ADC%d indisponível: %s", adc_unit(),
                      esp_err_to_name(err));
        set_failed(detail);
        return err;
    }

    adc_oneshot_chan_cfg_t chan_cfg = {};
    chan_cfg.atten = kAtten;
    chan_cfg.bitwidth = ADC_BITWIDTH_DEFAULT;

    err = adc_oneshot_config_channel(unit_handle_, channel_, &chan_cfg);
    if (err != ESP_OK) {
        std::snprintf(detail, sizeof(detail), "canal não configurou: %s", esp_err_to_name(err));
        set_failed(detail);
        return err;
    }

    calibrated_ = create_calibration(unit_, channel_, &cali_);
    if (!calibrated_) {
        ESP_LOGW(TAG, "%s: sem calibração de fábrica; a leitura fica aproximada", name());
    }

    std::snprintf(detail, sizeof(detail), "GPIO%d - ADC%d canal %d%s", gpio_, adc_unit(),
                  static_cast<int>(channel_), calibrated_ ? " - calibrado" : " - sem calibração");
    set_ready(detail);
    ESP_LOGI(TAG, "%s pronto: %s", name(), detail);
    return ESP_OK;
}

std::optional<int> AnalogSensor::read_pin_millivolts() {
    if (!ready()) {
        return std::nullopt;
    }

    int sum = 0;
    int valid_count = 0;

    for (int i = 0; i < samples_; ++i) {
        int raw = 0;
        if (adc_oneshot_read(unit_handle_, channel_, &raw) != ESP_OK) {
            continue;
        }

        int mv = raw;
        if (calibrated_ && adc_cali_raw_to_voltage(cali_, raw, &mv) != ESP_OK) {
            continue;
        }

        sum += mv;
        ++valid_count;
    }

    if (valid_count == 0) {
        return std::nullopt;
    }

    return sum / valid_count;
}

std::optional<float> AnalogSensor::read_pin_volts() {
    const auto mv = read_pin_millivolts();
    if (!mv.has_value()) {
        return std::nullopt;
    }
    return static_cast<float>(*mv) / 1000.0f;
}

}
