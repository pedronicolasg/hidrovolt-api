#include "http/router.hpp"

#include "esp_log.h"
#include "http/controllers/device.hpp"
#include "http/controllers/health.hpp"
#include "http/controllers/settings.hpp"
#include "http/controllers/system.hpp"
#include "http/controllers/telemetry.hpp"
#include "http/response.hpp"

extern "C" {
extern const char index_html_start[] asm("_binary_index_html_start");
extern const char index_html_end[] asm("_binary_index_html_end");
}

namespace hidrovolt::http::router {
namespace {

constexpr const char* TAG = "router";

AppState* state_of(httpd_req_t* request) {
    return static_cast<AppState*>(request->user_ctx);
}

esp_err_t get_index(httpd_req_t* request) {
    const size_t length = index_html_end - index_html_start - 1;

    httpd_resp_set_type(request, "text/html; charset=utf-8");
    return httpd_resp_send(request, index_html_start, length);
}

esp_err_t get_health(httpd_req_t* request) {
    return dispatch(request,
                    [](httpd_req_t* r) { return controllers::health::show(*state_of(r)); });
}

esp_err_t get_device(httpd_req_t* request) {
    return dispatch(request,
                    [](httpd_req_t* r) { return controllers::device::show(*state_of(r)); });
}

esp_err_t get_system(httpd_req_t* request) {
    return dispatch(request, [](httpd_req_t*) { return controllers::system::show(); });
}

esp_err_t get_telemetry(httpd_req_t* request) {
    return dispatch(request,
                    [](httpd_req_t* r) { return controllers::telemetry::latest(*state_of(r)); });
}

esp_err_t get_history(httpd_req_t* request) {
    return dispatch(
        request, [](httpd_req_t* r) { return controllers::telemetry::history(*state_of(r), r); });
}

esp_err_t get_config(httpd_req_t* request) {
    return dispatch(request,
                    [](httpd_req_t* r) { return controllers::settings::show(*state_of(r)); });
}

esp_err_t put_config_wifi(httpd_req_t* request) {
    return dispatch(request, [](httpd_req_t* r) {
        return controllers::settings::update_wifi(*state_of(r), r);
    });
}

esp_err_t put_config_device(httpd_req_t* request) {
    return dispatch(request, [](httpd_req_t* r) {
        return controllers::settings::update_device(*state_of(r), r);
    });
}

esp_err_t post_reboot(httpd_req_t* request) {
    return dispatch(request, [](httpd_req_t* r) { return controllers::system::reboot(r); });
}

esp_err_t options_any(httpd_req_t* request) {
    return dispatch(request, [](httpd_req_t*) { return Payload::empty(); });
}

esp_err_t not_found(httpd_req_t* request) {
    return dispatch(request, [](httpd_req_t*) -> Result<Payload> { return ApiError::not_found(); });
}

esp_err_t add(httpd_handle_t server, const char* uri, httpd_method_t method,
              esp_err_t (*handler)(httpd_req_t*), AppState* state) {
    httpd_uri_t route = {};
    route.uri = uri;
    route.method = method;
    route.handler = handler;
    route.user_ctx = state;

    const esp_err_t err = httpd_register_uri_handler(server, &route);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "falha ao registrar %s: %s", uri, esp_err_to_name(err));
    }
    return err;
}

}  // namespace

esp_err_t register_routes(httpd_handle_t server, AppState* state) {
    struct Route {
        const char* uri;
        httpd_method_t method;
        esp_err_t (*handler)(httpd_req_t*);
    };

    static const Route routes[] = {
        {"/", HTTP_GET, get_index},
        {"/api/v1/health", HTTP_GET, get_health},
        {"/api/v1/device", HTTP_GET, get_device},
        {"/api/v1/system", HTTP_GET, get_system},
        {"/api/v1/telemetry", HTTP_GET, get_telemetry},
        {"/api/v1/telemetry/history", HTTP_GET, get_history},
        {"/api/v1/config", HTTP_GET, get_config},
        {"/api/v1/config/wifi", HTTP_PUT, put_config_wifi},
        {"/api/v1/config/device", HTTP_PUT, put_config_device},
        {"/api/v1/system/reboot", HTTP_POST, post_reboot},

        {"/*", HTTP_OPTIONS, options_any},
        {"/*", HTTP_GET, not_found},
        {"/*", HTTP_POST, not_found},
        {"/*", HTTP_PUT, not_found},
        {"/*", HTTP_DELETE, not_found},
    };

    for (const auto& route : routes) {
        const esp_err_t err = add(server, route.uri, route.method, route.handler, state);
        if (err != ESP_OK) {
            return err;
        }
    }

    return ESP_OK;
}

}  // namespace hidrovolt::http::router
