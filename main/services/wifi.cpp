#include "services/wifi.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "config.hpp"
#include "esp_log.h"
#include "esp_wifi.h"

namespace hidrovolt::services {
namespace {

constexpr const char* TAG = "wifi";

constexpr EventBits_t kConnectedBit = BIT0;
constexpr EventBits_t kFailedBit = BIT1;

constexpr int kMaxRetries = 5;

constexpr TickType_t kConnectTimeout = pdMS_TO_TICKS(20000);

size_t copy_into(uint8_t* destination, size_t capacity, const std::string& source) {
    const size_t length = std::min(source.size(), capacity);
    std::memcpy(destination, source.data(), length);
    if (length < capacity) {
        destination[length] = '\0';
    }
    return length;
}

std::string ip_to_string(const esp_netif_ip_info_t& info) {
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), IPSTR, IP2STR(&info.ip));
    return buffer;
}

}  // namespace

void WifiService::event_handler(void* arg, esp_event_base_t base, int32_t id, void* data) {
    auto* self = static_cast<WifiService*>(arg);

    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
        return;
    }

    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        self->on_disconnected();
        return;
    }

    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        self->on_got_ip(data);
        return;
    }

    if (base == WIFI_EVENT && id == WIFI_EVENT_AP_STACONNECTED) {
        ESP_LOGI(TAG, "um cliente entrou no AP de configuracao");
    }
}

void WifiService::on_disconnected() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.connected = false;
    }

    if (retries_ < kMaxRetries) {
        ++retries_;
        ESP_LOGW(TAG, "link caiu, tentativa %d de %d", retries_, kMaxRetries);
        esp_wifi_connect();
        return;
    }

    if (events_ != nullptr) {
        xEventGroupSetBits(events_, kFailedBit);
    }
}

void WifiService::on_got_ip(void* event_data) {
    const auto* event = static_cast<ip_event_got_ip_t*>(event_data);

    {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.ip = ip_to_string(event->ip_info);
        status_.connected = true;
    }

    ESP_LOGI(TAG, "conectado, ip %s", status().ip.c_str());

    retries_ = 0;

    if (events_ != nullptr) {
        xEventGroupSetBits(events_, kConnectedBit);
    }
}

esp_err_t WifiService::init_stack() {
    ESP_ERROR_CHECK(esp_netif_init());

    const esp_err_t loop_err = esp_event_loop_create_default();
    if (loop_err != ESP_OK && loop_err != ESP_ERR_INVALID_STATE) {
        return loop_err;
    }

    sta_netif_ = esp_netif_create_default_wifi_sta();
    ap_netif_ = esp_netif_create_default_wifi_ap();
    if (sta_netif_ == nullptr || ap_netif_ == nullptr) {
        ESP_LOGE(TAG, "nao foi possivel criar as interfaces de rede");
        return ESP_FAIL;
    }

    wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init_config));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &WifiService::event_handler, this, nullptr));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &WifiService::event_handler, this, nullptr));

    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));

    events_ = xEventGroupCreate();
    return events_ != nullptr ? ESP_OK : ESP_ERR_NO_MEM;
}

esp_err_t WifiService::connect_station(const domain::WifiCredentials& credentials,
                                       const std::string& hostname) {
    esp_netif_set_hostname(sta_netif_, hostname.c_str());

    wifi_config_t wifi_config{};
    copy_into(wifi_config.sta.ssid, sizeof(wifi_config.sta.ssid), credentials.ssid);
    copy_into(wifi_config.sta.password, sizeof(wifi_config.sta.password), credentials.password);

    wifi_config.sta.threshold.authmode =
        credentials.password.empty() ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));

    {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.mode = domain::NetworkMode::kStation;
        status_.ssid = credentials.ssid;
        status_.ip = "0.0.0.0";
        status_.connected = false;
    }

    retries_ = 0;
    xEventGroupClearBits(events_, kConnectedBit | kFailedBit);

    ESP_LOGI(TAG, "conectando em '%s'", credentials.ssid.c_str());
    ESP_ERROR_CHECK(esp_wifi_start());

    const EventBits_t bits =
        xEventGroupWaitBits(events_, kConnectedBit | kFailedBit, pdFALSE, pdFALSE, kConnectTimeout);

    if ((bits & kConnectedBit) != 0) {
        return ESP_OK;
    }

    if ((bits & kFailedBit) != 0) {
        ESP_LOGW(TAG, "nao foi possivel conectar em '%s'", credentials.ssid.c_str());
    } else {
        ESP_LOGW(TAG, "tempo esgotado conectando em '%s'", credentials.ssid.c_str());
    }

    return ESP_FAIL;
}

esp_err_t WifiService::start_access_point(const std::string& ap_suffix) {
    esp_wifi_stop();

    const std::string ssid = std::string(config::kSetupApSsid) + "-" + ap_suffix;
    const std::string password = config::kSetupApPassword;

    wifi_config_t wifi_config{};
    const size_t ssid_length = copy_into(wifi_config.ap.ssid, sizeof(wifi_config.ap.ssid), ssid);
    wifi_config.ap.ssid_len = static_cast<uint8_t>(ssid_length);
    copy_into(wifi_config.ap.password, sizeof(wifi_config.ap.password), password);
    wifi_config.ap.channel = 6;
    wifi_config.ap.max_connection = 4;

    if (password.size() >= 8) {
        wifi_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    } else {
        ESP_LOGW(TAG, "senha do AP tem menos de 8 caracteres; subindo rede aberta");
        wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    esp_netif_ip_info_t ip_info{};
    esp_netif_get_ip_info(ap_netif_, &ip_info);

    {
        std::lock_guard<std::mutex> lock(mutex_);
        status_.mode = domain::NetworkMode::kAccessPoint;
        status_.ssid = ssid;
        status_.ip = ip_to_string(ip_info);
        status_.connected = true;
    }

    ESP_LOGW(TAG, "modo de configuracao: conecte-se a rede '%s' e acesse http://%s/", ssid.c_str(),
             status().ip.c_str());

    return ESP_OK;
}

esp_err_t WifiService::start(const std::optional<domain::WifiCredentials>& credentials,
                             const std::string& hostname, const std::string& ap_suffix) {
    const esp_err_t err = init_stack();
    if (err != ESP_OK) {
        return err;
    }

    if (credentials.has_value()) {
        if (connect_station(*credentials, hostname) == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "caindo para o modo de configuracao");
    } else {
        ESP_LOGW(TAG, "sem credenciais provisionadas");
    }

    return start_access_point(ap_suffix);
}

domain::NetworkStatus WifiService::status() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return status_;
}

}  // namespace hidrovolt::services
