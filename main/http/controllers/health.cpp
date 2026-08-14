#include "http/controllers/health.hpp"

#include "http/views.hpp"

namespace hidrovolt::http::controllers::health {

Result<Payload> show(const AppState& state) {
    return Payload::ok(views::health(state));
}

}  // namespace hidrovolt::http::controllers::health
