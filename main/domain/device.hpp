#pragma once

#include <cstdint>
#include <string>

namespace hidrovolt::domain {

struct DeviceIdentity {
    std::string name;
    std::string hostname;
    std::string url;
    std::string serial;
    std::string mac;
    std::string chip;
    std::string firmware_version;

    std::string short_id() const {
        return serial.size() <= 6 ? serial : serial.substr(serial.size() - 6);
    }
};

struct SystemSnapshot {
    std::string chip;
    uint8_t cores;
    uint64_t uptime_s;
    uint32_t heap_free_bytes;
    uint32_t heap_min_free_bytes;
    std::string reset_reason;
    std::string idf_version;
    std::string firmware_version;
};

}  // namespace hidrovolt::domain
