#include "error.hpp"

namespace hidrovolt {

int ApiError::status() const {
    switch (kind_) {
        case ErrorKind::kBadRequest:
            return 400;
        case ErrorKind::kUnauthorized:
            return 401;
        case ErrorKind::kNotFound:
            return 404;
        case ErrorKind::kPayloadTooLarge:
            return 413;
        case ErrorKind::kInternal:
            break;
    }
    return 500;
}

const char* ApiError::code() const {
    switch (kind_) {
        case ErrorKind::kBadRequest:
            return "bad_request";
        case ErrorKind::kUnauthorized:
            return "unauthorized";
        case ErrorKind::kNotFound:
            return "not_found";
        case ErrorKind::kPayloadTooLarge:
            return "payload_too_large";
        case ErrorKind::kInternal:
            break;
    }
    return "internal_error";
}

}  // namespace hidrovolt
