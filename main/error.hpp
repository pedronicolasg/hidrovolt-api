#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace hidrovolt {

enum class ErrorKind {
    kBadRequest,
    kUnauthorized,
    kNotFound,
    kPayloadTooLarge,
    kInternal,
};

class ApiError {
public:
    static ApiError bad_request(std::string message) {
        return ApiError(ErrorKind::kBadRequest, "requisicao invalida: " + std::move(message));
    }

    static ApiError unauthorized() {
        return ApiError(ErrorKind::kUnauthorized, "credencial ausente ou invalida");
    }

    static ApiError not_found() { return ApiError(ErrorKind::kNotFound, "recurso nao encontrado"); }

    static ApiError payload_too_large(std::size_t max_bytes) {
        return ApiError(ErrorKind::kPayloadTooLarge,
                        "corpo da requisicao excede " + std::to_string(max_bytes) + " bytes");
    }

    static ApiError internal(std::string message) {
        return ApiError(ErrorKind::kInternal, "erro interno: " + std::move(message));
    }

    ErrorKind kind() const { return kind_; }

    int status() const;

    const char* code() const;

    const std::string& message() const { return message_; }

private:
    ApiError(ErrorKind kind, std::string message) : kind_(kind), message_(std::move(message)) {}

    ErrorKind kind_;
    std::string message_;
};

template <typename T>
class Result {
public:
    Result(T value) : value_(std::move(value)) {}
    Result(ApiError error) : error_(std::move(error)) {}

    bool ok() const { return !error_.has_value(); }

    T& value() { return *value_; }
    const T& value() const { return *value_; }

    const ApiError& error() const { return *error_; }

private:
    std::optional<T> value_;
    std::optional<ApiError> error_;
};

}  // namespace hidrovolt
