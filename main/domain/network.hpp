#pragma once

#include <optional>
#include <string>

namespace hidrovolt::domain {

enum class NetworkMode {
    kStation,
    kAccessPoint,
};

const char* to_string(NetworkMode mode);

struct NetworkStatus {
    NetworkMode mode = NetworkMode::kAccessPoint;
    std::string ssid;
    std::string ip;
    bool connected = false;
};

struct WifiCredentials {
    std::string ssid;
    std::string password;

    std::optional<std::string> validate() const;
};

}  // namespace hidrovolt::domain
