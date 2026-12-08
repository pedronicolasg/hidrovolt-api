#pragma once

#include <optional>

#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_oneshot.h"
#include "hal/component.hpp"

namespace hidrovolt::hal {

class AnalogSensor : public Component {
public:
    AnalogSensor(int gpio, int samples);
    ~AnalogSensor() override;

    esp_err_t begin() override;

    std::optional<float> read_pin_volts();

    int gpio() const { return gpio_; }

    int adc_unit() const;

    bool blocked_by_wifi() const { return blocked_by_wifi_; }

protected:
    std::optional<int> read_pin_millivolts();

private:
    int gpio_;
    int samples_;

    adc_unit_t unit_{};
    adc_channel_t channel_{};
    adc_oneshot_unit_handle_t unit_handle_ = nullptr;
    adc_cali_handle_t cali_ = nullptr;

    bool configured_ = false;
    bool calibrated_ = false;
    bool blocked_by_wifi_ = false;
};

}
