#pragma once

#include <mutex>
#include <optional>
#include <string>

#include "domain/network.hpp"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

namespace hidrovolt::services {

class WifiService {
public:
    esp_err_t start(const std::optional<domain::WifiCredentials>& credentials,
                    const std::string& hostname, const std::string& ap_suffix);

    domain::NetworkStatus status() const;

private:
    esp_err_t init_stack();
    esp_err_t connect_station(const domain::WifiCredentials& credentials,
                              const std::string& hostname);
    esp_err_t start_access_point(const std::string& ap_suffix);

    static void event_handler(void* arg, esp_event_base_t base, int32_t id, void* data);

    void on_disconnected();
    void on_got_ip(void* event_data);

    esp_netif_t* sta_netif_ = nullptr;
    esp_netif_t* ap_netif_ = nullptr;

    EventGroupHandle_t events_ = nullptr;

    int retries_ = 0;

    domain::NetworkStatus status_;
    mutable std::mutex mutex_;
};

}  // namespace hidrovolt::services
