#pragma once

#include <string>
#include <utility>

#include "esp_err.h"

namespace hidrovolt::hal {

// Falha em um componente não derruba o firmware: ele fica como não-pronto e o motivo
// aparece em GET /api/v1/hardware.
class Component {
public:
    virtual ~Component() = default;

    virtual const char* name() const = 0;

    virtual esp_err_t begin() = 0;

    bool ready() const { return ready_; }

    const std::string& status() const { return status_; }

protected:
    void set_ready(std::string detail) {
        ready_ = true;
        status_ = std::move(detail);
    }

    void set_failed(std::string reason) {
        ready_ = false;
        status_ = std::move(reason);
    }

private:
    bool ready_ = false;
    std::string status_ = "não inicializado";
};

}
