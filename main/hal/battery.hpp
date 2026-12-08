#pragma once

#include "hal/component.hpp"
#include "hal/hardware_config.hpp"

namespace hidrovolt::hal {

class Battery : public Component {
public:
    explicit Battery(const BatteryConfig& cfg);

    const char* name() const override { return "battery"; }

    esp_err_t begin() override;

    float soc_from_voltage(float volts) const;

    float usable_ah(float soc_pct) const;

    float autonomy_hours(float soc_pct, float load_a) const;

    float capacity_ah() const { return capacity_ah_; }
    float usable_fraction() const { return usable_fraction_; }

private:
    float capacity_ah_;
    float usable_fraction_;
};

}
