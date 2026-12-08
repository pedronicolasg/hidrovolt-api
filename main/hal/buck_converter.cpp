#include "hal/buck_converter.hpp"

#include <cstdio>

namespace hidrovolt::hal {
namespace {

constexpr float kNoiseThresholdA = 0.08f;
}

BuckConverter::BuckConverter(const BuckConfig& cfg)
    : output_v_(cfg.output_v), efficiency_(cfg.efficiency) {}

esp_err_t BuckConverter::begin() {
    char detail[80];
    std::snprintf(detail, sizeof(detail), "saída %.1f V - eficiência %.0f%%", output_v_,
                  efficiency_ * 100.0f);
    set_ready(detail);
    return ESP_OK;
}

bool BuckConverter::active(float input_current_a) const {
    return input_current_a > kNoiseThresholdA;
}

float BuckConverter::output_power_w(float input_power_w) const {
    return input_power_w * efficiency_;
}

}
