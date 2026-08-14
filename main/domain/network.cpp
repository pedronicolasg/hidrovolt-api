#include "domain/network.hpp"

namespace hidrovolt::domain {

const char* to_string(NetworkMode mode) {
    return mode == NetworkMode::kStation ? "station" : "access_point";
}

std::optional<std::string> WifiCredentials::validate() const {
    if (ssid.empty()) {
        return "ssid nao pode ser vazio";
    }
    if (ssid.size() > 32) {
        return "ssid excede 32 bytes";
    }
    if (!password.empty() && password.size() < 8) {
        return "senha WPA2 precisa de ao menos 8 caracteres";
    }
    if (password.size() > 63) {
        return "senha excede 63 bytes";
    }
    return std::nullopt;
}

}  // namespace hidrovolt::domain
