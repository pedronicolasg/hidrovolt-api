idf_component_register(
    SRCS
        "main.cpp"
        "app.cpp"
        "error.cpp"
        "domain/network.cpp"
        "services/mdns.cpp"
        "services/sensors.cpp"
        "services/storage.cpp"
        "services/system.cpp"
        "services/telemetry.cpp"
        "services/wifi.cpp"
        "http/middleware.cpp"
        "http/request.cpp"
        "http/response.cpp"
        "http/router.cpp"
        "http/server.cpp"
        "http/views.cpp"
        "http/controllers/device.cpp"
        "http/controllers/health.cpp"
        "http/controllers/settings.cpp"
        "http/controllers/system.cpp"
        "http/controllers/telemetry.cpp"

    INCLUDE_DIRS "."

    EMBED_TXTFILES "http/index.html"

    REQUIRES
        esp_app_format
        esp_event
        esp_hw_support
        esp_http_server
        esp_netif
        esp_system
        esp_timer
        esp_wifi
        json
        nvs_flash
)
