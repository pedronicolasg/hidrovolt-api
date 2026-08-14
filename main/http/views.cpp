#include "http/views.hpp"

#include <memory>

#include "cJSON.h"
#include "config.hpp"
#include "services/system.hpp"

namespace hidrovolt::http::views {
namespace {

struct JsonDeleter {
    void operator()(cJSON* node) const { cJSON_Delete(node); }
};
using JsonPtr = std::unique_ptr<cJSON, JsonDeleter>;

struct JsonTextDeleter {
    void operator()(char* text) const { cJSON_free(text); }
};
using JsonText = std::unique_ptr<char, JsonTextDeleter>;

std::string to_text(const JsonPtr& root) {
    if (!root) {
        return "{}";
    }

    JsonText text(cJSON_PrintUnformatted(root.get()));
    return text ? std::string(text.get()) : "{}";
}

cJSON* reading_object(const domain::Reading& reading) {
    cJSON* node = cJSON_CreateObject();
    if (node == nullptr) {
        return nullptr;
    }

    cJSON_AddNumberToObject(node, "uptime_ms", static_cast<double>(reading.uptime_ms));
    cJSON_AddNumberToObject(node, "flow_lpm", reading.flow_lpm);
    cJSON_AddNumberToObject(node, "pressure_bar", reading.pressure_bar);
    cJSON_AddNumberToObject(node, "voltage_v", reading.voltage_v);
    cJSON_AddNumberToObject(node, "current_a", reading.current_a);
    cJSON_AddNumberToObject(node, "power_w", reading.power_w);
    return node;
}

void add_network(cJSON* parent, const domain::NetworkStatus& network) {
    cJSON* node = cJSON_CreateObject();
    if (node == nullptr) {
        return;
    }

    cJSON_AddStringToObject(node, "mode", domain::to_string(network.mode));
    cJSON_AddStringToObject(node, "ssid", network.ssid.c_str());
    cJSON_AddStringToObject(node, "ip", network.ip.c_str());
    cJSON_AddBoolToObject(node, "connected", network.connected);
    cJSON_AddItemToObject(parent, "network", node);
}

}  // namespace

std::string health(const AppState& state) {
    JsonPtr root(cJSON_CreateObject());
    if (!root) {
        return "{}";
    }

    const auto network = state.network();

    cJSON_AddStringToObject(root.get(), "status", "ok");
    cJSON_AddNumberToObject(root.get(), "uptime_s",
                            static_cast<double>(services::system::uptime_ms() / 1000));
    cJSON_AddStringToObject(root.get(), "firmware_version",
                            state.identity.firmware_version.c_str());
    cJSON_AddStringToObject(root.get(), "hostname", state.identity.hostname.c_str());
    cJSON_AddStringToObject(root.get(), "network_mode", domain::to_string(network.mode));
    cJSON_AddBoolToObject(root.get(), "connected", network.connected);

    return to_text(root);
}

std::string device(const AppState& state) {
    JsonPtr root(cJSON_CreateObject());
    if (!root) {
        return "{}";
    }

    cJSON* node = cJSON_CreateObject();
    if (node != nullptr) {
        cJSON_AddStringToObject(node, "name", state.identity.name.c_str());
        cJSON_AddStringToObject(node, "hostname", state.identity.hostname.c_str());
        cJSON_AddStringToObject(node, "url", state.identity.url.c_str());
        cJSON_AddStringToObject(node, "serial", state.identity.serial.c_str());
        cJSON_AddStringToObject(node, "mac", state.identity.mac.c_str());
        cJSON_AddStringToObject(node, "chip", state.identity.chip.c_str());
        cJSON_AddStringToObject(node, "firmware_version", state.identity.firmware_version.c_str());
        cJSON_AddItemToObject(root.get(), "device", node);
    }

    add_network(root.get(), state.network());

    return to_text(root);
}

std::string system(const domain::SystemSnapshot& snapshot) {
    JsonPtr root(cJSON_CreateObject());
    if (!root) {
        return "{}";
    }

    cJSON_AddStringToObject(root.get(), "chip", snapshot.chip.c_str());
    cJSON_AddNumberToObject(root.get(), "cores", snapshot.cores);
    cJSON_AddNumberToObject(root.get(), "uptime_s", static_cast<double>(snapshot.uptime_s));
    cJSON_AddNumberToObject(root.get(), "heap_free_bytes",
                            static_cast<double>(snapshot.heap_free_bytes));
    cJSON_AddNumberToObject(root.get(), "heap_min_free_bytes",
                            static_cast<double>(snapshot.heap_min_free_bytes));
    cJSON_AddStringToObject(root.get(), "reset_reason", snapshot.reset_reason.c_str());
    cJSON_AddStringToObject(root.get(), "idf_version", snapshot.idf_version.c_str());
    cJSON_AddStringToObject(root.get(), "firmware_version", snapshot.firmware_version.c_str());

    return to_text(root);
}

std::string telemetry(const std::optional<domain::Reading>& reading, std::size_t samples_stored) {
    JsonPtr root(cJSON_CreateObject());
    if (!root) {
        return "{}";
    }

    if (reading.has_value()) {
        cJSON* node = reading_object(*reading);
        if (node != nullptr) {
            cJSON_AddItemToObject(root.get(), "reading", node);
        }
    } else {
        cJSON_AddNullToObject(root.get(), "reading");
    }

    cJSON_AddNumberToObject(root.get(), "samples_stored", static_cast<double>(samples_stored));
    cJSON_AddNumberToObject(root.get(), "interval_ms",
                            static_cast<double>(hidrovolt::config::kTelemetryIntervalMs));

    return to_text(root);
}

std::string history(const std::vector<domain::Reading>& readings) {
    JsonPtr root(cJSON_CreateObject());
    if (!root) {
        return "{}";
    }

    cJSON_AddNumberToObject(root.get(), "count", static_cast<double>(readings.size()));
    cJSON_AddNumberToObject(root.get(), "interval_ms",
                            static_cast<double>(hidrovolt::config::kTelemetryIntervalMs));

    cJSON* list = cJSON_CreateArray();
    if (list != nullptr) {
        for (const auto& reading : readings) {
            cJSON* node = reading_object(reading);
            if (node != nullptr) {
                cJSON_AddItemToArray(list, node);
            }
        }
        cJSON_AddItemToObject(root.get(), "readings", list);
    }

    return to_text(root);
}

std::string config(const AppState& state) {
    JsonPtr root(cJSON_CreateObject());
    if (!root) {
        return "{}";
    }

    const auto ssid = state.settings.provisioned_ssid();

    cJSON_AddStringToObject(root.get(), "hostname", state.identity.hostname.c_str());
    cJSON_AddStringToObject(root.get(), "mdns_url", state.identity.url.c_str());

    if (ssid.has_value()) {
        cJSON_AddStringToObject(root.get(), "wifi_ssid", ssid->c_str());
    } else {
        cJSON_AddNullToObject(root.get(), "wifi_ssid");
    }

    cJSON_AddBoolToObject(root.get(), "wifi_provisioned", ssid.has_value());

    const bool api_key_required = !std::string(hidrovolt::config::kApiKey).empty();
    cJSON_AddBoolToObject(root.get(), "api_key_required", api_key_required);
    cJSON_AddNumberToObject(root.get(), "telemetry_interval_ms",
                            static_cast<double>(hidrovolt::config::kTelemetryIntervalMs));

    return to_text(root);
}

std::string ack(const std::string& message) {
    JsonPtr root(cJSON_CreateObject());
    if (!root) {
        return "{}";
    }

    cJSON_AddBoolToObject(root.get(), "accepted", true);
    cJSON_AddStringToObject(root.get(), "message", message.c_str());

    return to_text(root);
}

}  // namespace hidrovolt::http::views
