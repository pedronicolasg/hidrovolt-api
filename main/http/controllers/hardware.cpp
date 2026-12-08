#include "http/controllers/hardware.hpp"

#include "http/views.hpp"

namespace hidrovolt::http::controllers::hardware {

Result<Payload> show(const AppState& state) {
    return Payload::ok(views::hardware(state));
}

}
