#include "hal/solar_panel.hpp"

#include <algorithm>
#include <cstdio>

namespace hidrovolt::hal {

SolarPanel::SolarPanel(const PanelConfig& cfg) : rated_w_(cfg.rated_w) {}

esp_err_t SolarPanel::begin() {
    char detail[64];
    std::snprintf(detail, sizeof(detail), "nominal %.0f W", rated_w_);
    set_ready(detail);
    return ESP_OK;
}

float SolarPanel::power_w(float current_a, float bus_volts) const {
    const float positive_current = std::max(current_a, 0.0f);
    return positive_current * bus_volts;
}

float SolarPanel::utilization_pct(float power) const {
    if (rated_w_ <= 0.0f) {
        return 0.0f;
    }
    return std::clamp((power / rated_w_) * 100.0f, 0.0f, 100.0f);
}

}
