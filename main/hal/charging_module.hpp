#pragma once

#include "domain/power.hpp"
#include "hal/component.hpp"
#include "hal/hardware_config.hpp"

namespace hidrovolt::hal {

class ChargingModule : public Component {
public:
    explicit ChargingModule(const ChargerConfig& cfg);

    const char* name() const override { return "charging_module"; }
    esp_err_t begin() override;

    domain::ChargeStage stage(float battery_v, float charge_current_a) const;

    bool charging(float battery_v, float charge_current_a) const;

    float bulk_v() const { return bulk_v_; }
    float float_v() const { return float_v_; }

private:
    float bulk_v_;
    float float_v_;
};

}
