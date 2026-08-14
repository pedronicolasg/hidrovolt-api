#include "http/controllers/system.hpp"

#include <cstdint>

#include "http/middleware.hpp"
#include "http/views.hpp"
#include "services/system.hpp"

namespace hidrovolt::http::controllers::system {
namespace {

constexpr uint32_t kRebootDelayMs = 500;

}

Result<Payload> show() {
    return Payload::ok(views::system(services::system::snapshot()));
}

Result<Payload> reboot(httpd_req_t* request) {
    if (const auto denied = middleware::require_api_key(request)) {
        return *denied;
    }

    services::system::schedule_restart(kRebootDelayMs);

    return Payload::accepted(views::ack("reinicio agendado"));
}

}  // namespace hidrovolt::http::controllers::system
