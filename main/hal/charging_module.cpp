#include "hal/charging_module.hpp"

#include <cstdio>

namespace hidrovolt::hal {
namespace {
constexpr float kNoiseThresholdA = 0.08f;
}

ChargingModule::ChargingModule(const ChargerConfig& cfg)
    : bulk_v_(cfg.bulk_v), float_v_(cfg.float_v) {}

esp_err_t ChargingModule::begin() {
    char detail[80];
    std::snprintf(detail, sizeof(detail), "absorção %.1f V - flutuação %.1f V", bulk_v_, float_v_);
    set_ready(detail);
    return ESP_OK;
}

domain::ChargeStage ChargingModule::stage(float battery_v, float charge_current_a) const {
    if (charge_current_a <= kNoiseThresholdA) {
        return domain::ChargeStage::kIdle;
    }
    if (battery_v >= bulk_v_) {
        return domain::ChargeStage::kAbsorption;
    }
    if (battery_v >= float_v_) {
        return domain::ChargeStage::kFloat;
    }
    return domain::ChargeStage::kBulk;
}

bool ChargingModule::charging(float battery_v, float charge_current_a) const {
    return stage(battery_v, charge_current_a) != domain::ChargeStage::kIdle;
}

}
