#pragma once

#include <optional>

#include "hal/analog_sensor.hpp"
#include "hal/hardware_config.hpp"

namespace hidrovolt::hal {

// Sensor Hall (ACS712/ACS758) entre o painel e o buck.
// ATENÇÃO: alimentado em 5 V, o ACS712 entrega até 4,5 V e queima o ADC de 3,3 V sem um
// divisor externo.
// O auto-zero só é válido se não houver corrente passando durante o boot.
class CurrentSensor : public AnalogSensor {
public:
    explicit CurrentSensor(const CurrentSensorConfig& cfg);

    const char* name() const override { return "current_sensor"; }

    esp_err_t begin() override;

    std::optional<float> read_amps();

    esp_err_t calibrate_zero();

    float zero_mv() const { return zero_mv_; }
    float mv_per_amp() const { return mv_per_amp_; }

private:
    float mv_per_amp_;
    float zero_mv_;
    float divider_ratio_;
    bool auto_zero_;
};

}
