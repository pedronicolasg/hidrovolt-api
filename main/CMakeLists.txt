idf_component_register(
    SRCS
        "main.cpp"
        "app.cpp"
        "error.cpp"

        "domain/network.cpp"
        "domain/power.cpp"

        "hal/analog_sensor.cpp"
        "hal/battery.cpp"
        "hal/buck_converter.cpp"
        "hal/charging_module.cpp"
        "hal/current_sensor.cpp"
        "hal/solar_panel.cpp"
        "hal/voltage_sensor.cpp"

        "services/mdns.cpp"
        "services/sensors.cpp"
        "services/storage.cpp"
        "services/system.cpp"
        "services/telemetry.cpp"
        "services/wifi.cpp"

        "http/middleware.cpp"
        "http/pwa.cpp"
        "http/request.cpp"
        "http/response.cpp"
        "http/router.cpp"
        "http/server.cpp"
        "http/views.cpp"
        "http/controllers/device.cpp"
        "http/controllers/hardware.cpp"
        "http/controllers/health.cpp"
        "http/controllers/settings.cpp"
        "http/controllers/system.cpp"
        "http/controllers/telemetry.cpp"

    INCLUDE_DIRS "."

    EMBED_TXTFILES
        "http/index.html"
        "http/manifest.webmanifest"
        "http/sw.js"

    EMBED_FILES
        "http/icon-192.png"
        "http/icon-512.png"

    REQUIRES
        esp_adc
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
