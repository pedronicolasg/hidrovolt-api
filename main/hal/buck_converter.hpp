#pragma once

#include "hal/component.hpp"
#include "hal/hardware_config.hpp"

namespace hidrovolt::hal {

class BuckConverter : public Component {
public:
    explicit BuckConverter(const BuckConfig& cfg);

    const char* name() const override { return "buck_converter"; }
    esp_err_t begin() override;

    bool active(float input_current_a) const;

    float output_power_w(float input_power_w) const;

    float output_v() const { return output_v_; }
    float efficiency() const { return efficiency_; }

private:
    float output_v_;
    float efficiency_;
};

}
