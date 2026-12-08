#include "hal/battery.hpp"

#include <cstdio>
#include <limits>

namespace hidrovolt::hal {
namespace {

// Curva tensão x carga de chumbo-ácido 12 V em repouso. Sob carga a leitura subestima;
// carregando, superestima.
struct Point {
    float volts;
    float pct;
};

constexpr Point kCurve[] = {
    {11.31f, 0.0f},  {11.58f, 10.0f}, {11.75f, 20.0f},  {11.90f, 30.0f},
    {12.06f, 40.0f}, {12.20f, 50.0f}, {12.32f, 60.0f},  {12.42f, 70.0f},
    {12.50f, 80.0f}, {12.62f, 90.0f}, {12.70f, 100.0f},
};

constexpr int kPointCount = sizeof(kCurve) / sizeof(kCurve[0]);

}

Battery::Battery(const BatteryConfig& cfg)
    : capacity_ah_(cfg.capacity_ah), usable_fraction_(cfg.usable_fraction) {}

esp_err_t Battery::begin() {
    char detail[96];
    std::snprintf(detail, sizeof(detail), "chumbo-ácido 12 V - %.0f Ah - %.0f%% utilizável",
                  capacity_ah_, usable_fraction_ * 100.0f);
    set_ready(detail);
    return ESP_OK;
}

float Battery::soc_from_voltage(float volts) const {
    if (volts <= kCurve[0].volts) {
        return 0.0f;
    }
    if (volts >= kCurve[kPointCount - 1].volts) {
        return 100.0f;
    }

    for (int i = 1; i < kPointCount; ++i) {
        if (volts <= kCurve[i].volts) {
            const Point& a = kCurve[i - 1];
            const Point& b = kCurve[i];
            return a.pct + ((volts - a.volts) / (b.volts - a.volts)) * (b.pct - a.pct);
        }
    }

    return 100.0f;
}

float Battery::usable_ah(float soc_pct) const {
    return (soc_pct / 100.0f) * capacity_ah_ * usable_fraction_;
}

float Battery::autonomy_hours(float soc_pct, float load_a) const {
    if (load_a <= 0.05f) {
        return std::numeric_limits<float>::infinity();
    }
    return usable_ah(soc_pct) / load_a;
}

}
