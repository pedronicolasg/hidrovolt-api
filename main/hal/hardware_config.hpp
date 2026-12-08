#pragma once

#include <cstdlib>

#include "sdkconfig.h"

namespace hidrovolt::hal {

// O Kconfig não tem tipo decimal, por isso as calibrações chegam como string.
inline float to_float(const char* text, float fallback) {
    if (text == nullptr || text[0] == '\0') {
        return fallback;
    }
    const float value = std::strtof(text, nullptr);
    return value == 0.0f ? fallback : value;
}

struct VoltageSensorConfig {
    int gpio = CONFIG_HV_VOLTAGE_SENSOR_GPIO;
    float divider_ratio = to_float(CONFIG_HV_VOLTAGE_DIVIDER_RATIO, 5.0f);
    float correction = to_float(CONFIG_HV_VOLTAGE_CORRECTION, 1.0f);
    int samples = 16;
};

struct CurrentSensorConfig {
    int gpio = CONFIG_HV_CURRENT_SENSOR_GPIO;
    float mv_per_amp = to_float(CONFIG_HV_CURRENT_MV_PER_AMP, 100.0f);
    float zero_mv = to_float(CONFIG_HV_CURRENT_ZERO_MV, 2500.0f);
    float divider_ratio = to_float(CONFIG_HV_CURRENT_DIVIDER_RATIO, 1.0f);
    bool auto_zero = CONFIG_HV_CURRENT_AUTO_ZERO;
    int samples = 32;
};

struct BatteryConfig {
    float capacity_ah = CONFIG_HV_BATTERY_CAPACITY_AH;
    float usable_fraction = CONFIG_HV_BATTERY_USABLE_PERCENT / 100.0f;
};

struct PanelConfig {
    float rated_w = CONFIG_HV_PANEL_RATED_W;
};

struct BuckConfig {
    float output_v = CONFIG_HV_BUCK_OUTPUT_MV / 1000.0f;
    float efficiency = CONFIG_HV_BUCK_EFFICIENCY_PERCENT / 100.0f;
};

struct ChargerConfig {
    float bulk_v = CONFIG_HV_CHARGER_BULK_MV / 1000.0f;
    float float_v = CONFIG_HV_CHARGER_FLOAT_MV / 1000.0f;
};

struct HardwareConfig {
    VoltageSensorConfig voltage;
    CurrentSensorConfig current;
    BatteryConfig battery;
    PanelConfig panel;
    BuckConfig buck;
    ChargerConfig charger;

    bool simulated =
#ifdef CONFIG_HV_SIMULATE_SENSORS
        true;
#else
        false;
#endif
};

}
