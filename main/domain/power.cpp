#include "domain/power.hpp"

namespace hidrovolt::domain {

const char* to_string(ChargeStage stage) {
    switch (stage) {
        case ChargeStage::kBulk:
            return "bulk";
        case ChargeStage::kAbsorption:
            return "absorption";
        case ChargeStage::kFloat:
            return "float";
        case ChargeStage::kIdle:
            break;
    }
    return "idle";
}

}
