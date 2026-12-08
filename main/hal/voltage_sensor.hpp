#pragma once

#include <optional>

#include "hal/analog_sensor.hpp"
#include "hal/hardware_config.hpp"

namespace hidrovolt::hal {

// Módulo "0-25 V" (30k/7k5, razão 5). O fator de correção compensa a tolerância dos
// resistores.
class VoltageSensor : public AnalogSensor {
public:
    explicit VoltageSensor(const VoltageSensorConfig& cfg);

    const char* name() const override { return "voltage_sensor"; }

    std::optional<float> read_volts();

    float divider_ratio() const { return divider_ratio_; }
    float correction() const { return correction_; }

private:
    float divider_ratio_;
    float correction_;
};

}
