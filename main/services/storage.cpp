#include "services/storage.hpp"

#include <algorithm>
#include <cctype>
#include <vector>

#include "config.hpp"
#include "esp_log.h"

namespace hidrovolt::services {
namespace {

constexpr const char* TAG = "storage";

constexpr const char* kKeySsid = "wifi_ssid";
constexpr const char* kKeyPassword = "wifi_pass";
constexpr const char* kKeyHostname = "hostname";

}  // namespace

esp_err_t SettingsRepository::open() {
    const esp_err_t err = nvs_open(config::kNvsNamespace, NVS_READWRITE, &handle_);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nao foi possivel abrir o namespace '%s': %s", config::kNvsNamespace,
                 esp_err_to_name(err));
        return err;
    }

    opened_ = true;
    return ESP_OK;
}

SettingsRepository::~SettingsRepository() {
    if (opened_) {
        nvs_close(handle_);
    }
}

std::optional<std::string> SettingsRepository::read(const char* key) {
    if (!opened_) {
        return std::nullopt;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    size_t length = 0;
    esp_err_t err = nvs_get_str(handle_, key, nullptr, &length);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return std::nullopt;
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "falha ao medir '%s': %s", key, esp_err_to_name(err));
        return std::nullopt;
    }

    std::vector<char> buffer(length);
    err = nvs_get_str(handle_, key, buffer.data(), &length);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "falha ao ler '%s': %s", key, esp_err_to_name(err));
        return std::nullopt;
    }

    std::string value(buffer.data());
    if (value.empty()) {
        return std::nullopt;
    }

    return value;
}

esp_err_t SettingsRepository::write(const char* key, const std::string& value) {
    if (!opened_) {
        return ESP_ERR_INVALID_STATE;
    }

    std::lock_guard<std::mutex> lock(mutex_);

    esp_err_t err = nvs_set_str(handle_, key, value.c_str());
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "falha ao gravar '%s': %s", key, esp_err_to_name(err));
        return err;
    }

    err = nvs_commit(handle_);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "falha ao consolidar '%s': %s", key, esp_err_to_name(err));
    }
    return err;
}

std::optional<domain::WifiCredentials> SettingsRepository::wifi_credentials() {
    if (const auto ssid = read(kKeySsid)) {
        domain::WifiCredentials credentials;
        credentials.ssid = *ssid;
        credentials.password = read(kKeyPassword).value_or("");
        return credentials;
    }

    const std::string embedded_ssid = config::kWifiSsid;
    if (!embedded_ssid.empty()) {
        domain::WifiCredentials credentials;
        credentials.ssid = embedded_ssid;
        credentials.password = config::kWifiPassword;
        return credentials;
    }

    return std::nullopt;
}

esp_err_t SettingsRepository::save_wifi_credentials(const domain::WifiCredentials& credentials) {
    const esp_err_t err = write(kKeySsid, credentials.ssid);
    if (err != ESP_OK) {
        return err;
    }
    return write(kKeyPassword, credentials.password);
}

std::optional<std::string> SettingsRepository::provisioned_ssid() {
    if (const auto credentials = wifi_credentials()) {
        return credentials->ssid;
    }
    return std::nullopt;
}

std::string SettingsRepository::hostname() {
    if (const auto stored = read(kKeyHostname)) {
        if (const auto valid = sanitize_hostname(*stored)) {
            return *valid;
        }
        ESP_LOGW(TAG, "hostname gravado e invalido, usando o padrao");
    }
    return config::kDefaultHostname;
}

esp_err_t SettingsRepository::set_hostname(const std::string& hostname) {
    return write(kKeyHostname, hostname);
}

std::optional<std::string> sanitize_hostname(const std::string& raw) {
    std::string hostname;
    hostname.reserve(raw.size());

    const auto first = raw.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) {
        return std::nullopt;
    }
    const auto last = raw.find_last_not_of(" \t\r\n");

    for (size_t i = first; i <= last; ++i) {
        hostname.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(raw[i]))));
    }

    if (hostname.empty() || hostname.size() > 32) {
        return std::nullopt;
    }
    if (hostname.front() == '-' || hostname.back() == '-') {
        return std::nullopt;
    }

    const bool valid = std::all_of(hostname.begin(), hostname.end(), [](unsigned char c) {
        return std::isalnum(c) != 0 || c == '-';
    });

    return valid ? std::optional<std::string>(hostname) : std::nullopt;
}

}  // namespace hidrovolt::services
