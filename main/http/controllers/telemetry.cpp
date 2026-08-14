#include "http/controllers/telemetry.hpp"

#include "config.hpp"
#include "http/request.hpp"
#include "http/views.hpp"

namespace hidrovolt::http::controllers::telemetry {
namespace {

constexpr std::size_t kDefaultLimit = 20;

}

Result<Payload> latest(const AppState& state) {
    return Payload::ok(views::telemetry(state.telemetry.latest(), state.telemetry.sample_count()));
}

Result<Payload> history(const AppState& state, httpd_req_t* request) {
    const std::size_t limit =
        request::query_size(request, "limit", kDefaultLimit, config::kTelemetryHistory);

    return Payload::ok(views::history(state.telemetry.history(limit)));
}

}  // namespace hidrovolt::http::controllers::telemetry
