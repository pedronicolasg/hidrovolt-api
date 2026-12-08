#include "hal/voltage_sensor.hpp"

namespace hidrovolt::hal {

VoltageSensor::VoltageSensor(const VoltageSensorConfig& cfg)
    : AnalogSensor(cfg.gpio, cfg.samples),
      divider_ratio_(cfg.divider_ratio),
      correction_(cfg.correction) {}

std::optional<float> VoltageSensor::read_volts() {
    const auto pin_volts = read_pin_volts();
    if (!pin_volts.has_value()) {
        return std::nullopt;
    }
    return *pin_volts * divider_ratio_ * correction_;
}

}
