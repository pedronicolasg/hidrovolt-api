#pragma once

#include <string>
#include <vector>

namespace hidrovolt::domain {

enum class ChargeStage {
    kIdle,
    kBulk,
    kAbsorption,
    kFloat,
};

const char* to_string(ChargeStage stage);

struct ComponentHealth {
    std::string name;
    bool ready = false;
    std::string status;
    int gpio = -1;
    int adc_unit = 0;
};

}
