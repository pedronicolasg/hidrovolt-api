#pragma once

#include "domain/device.hpp"
#include "esp_err.h"

namespace hidrovolt::services::mdns {

esp_err_t start(const domain::DeviceIdentity& identity);

}
