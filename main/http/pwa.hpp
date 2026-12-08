#pragma once

#include "esp_http_server.h"
#include "state.hpp"

namespace hidrovolt::http::pwa {

// O PWA só é oferecido por nome .local e em modo station: um app instalado pelo IP ou pelo
// ponto de acesso de configuração guardaria um endereço que deixa de existir.
// A checagem do servidor é a que vale; a do navegador pode ser contornada.
bool allowed(httpd_req_t* request, const AppState& state);

}
