#pragma once

#include <mutex>
#include <optional>
#include <string>

#include "domain/network.hpp"
#include "esp_err.h"
#include "nvs.h"

namespace hidrovolt::services {

class SettingsRepository {
public:
    esp_err_t open();

    ~SettingsRepository();

    std::optional<domain::WifiCredentials> wifi_credentials();

    esp_err_t save_wifi_credentials(const domain::WifiCredentials& credentials);

    std::optional<std::string> provisioned_ssid();

    std::string hostname();

    esp_err_t set_hostname(const std::string& hostname);

private:
    std::optional<std::string> read(const char* key);
    esp_err_t write(const char* key, const std::string& value);

    nvs_handle_t handle_ = 0;
    bool opened_ = false;

    std::mutex mutex_;
};

std::optional<std::string> sanitize_hostname(const std::string& raw);

}  // namespace hidrovolt::services
