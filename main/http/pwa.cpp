#include "http/pwa.hpp"

#include <algorithm>
#include <cctype>
#include <string>

#include "domain/network.hpp"
#include "http/request.hpp"

namespace hidrovolt::http::pwa {
namespace {

constexpr const char* kMdnsSuffix = ".local";

std::string host_without_port(const std::string& raw_host) {
    std::string host = raw_host.substr(0, raw_host.find(':'));
    std::transform(host.begin(), host.end(), host.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return host;
}

bool ends_with(const std::string& text, const char* sufixo) {
    const std::string s(sufixo);
    return text.size() > s.size() && text.compare(text.size() - s.size(), s.size(), s) == 0;
}

}

bool allowed(httpd_req_t* request, const AppState& state) {
    if (state.network().mode != domain::NetworkMode::kStation) {
        return false;
    }

    const auto host = request::header(request, "Host");
    if (!host.has_value()) {
        return false;
    }

    return ends_with(host_without_port(*host), kMdnsSuffix);
}

}
