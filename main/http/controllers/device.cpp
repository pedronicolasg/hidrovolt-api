#include "http/controllers/device.hpp"

#include "http/views.hpp"

namespace hidrovolt::http::controllers::device {

Result<Payload> show(const AppState& state) {
    return Payload::ok(views::device(state));
}

}  // namespace hidrovolt::http::controllers::device
