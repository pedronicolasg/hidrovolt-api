#pragma once

#include "hal/component.hpp"
#include "hal/hardware_config.hpp"

namespace hidrovolt::hal {

// Não há sensor de tensão no painel: a potência usa a tensão do banco, então fica abaixo da
// potência bruta que o painel entrega na própria tensão de trabalho.
class SolarPanel : public Component {
public:
    explicit SolarPanel(const PanelConfig& cfg);

    const char* name() const override { return "solar_panel"; }
    esp_err_t begin() override;

    float power_w(float current_a, float bus_volts) const;

    float utilization_pct(float power) const;

    float rated_w() const { return rated_w_; }

private:
    float rated_w_;
};

}
