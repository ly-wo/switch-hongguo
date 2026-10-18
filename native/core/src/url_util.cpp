#include "hongguo/url_util.hpp"

#include <cctype>
#include <cstring>

namespace hongguo {

static bool hostAllowed(const std::string& host) {
    if (host == "hongguoduanju.com") return true;
    const std::string suffix = ".hongguoduanju.com";
    if (host.size() > suffix.size() && host.compare(host.size() - suffix.size(), suffix.size(), suffix) == 0)
        return true;
    return false;
}

bool isHongguoSiteUrl(const std::string& url) {
    const char* prefixes[] = {"https://", "http://"};
    for (const char* p : prefixes) {
        if (url.find(p) != 0) continue;
        const size_t host_start = strlen(p);
        const size_t slash = url.find('/', host_start);
        const size_t at = url.find('@', host_start);
        if (at != std::string::npos && (slash == std::string::npos || at < slash)) return false;
        std::string host =
            slash == std::string::npos ? url.substr(host_start) : url.substr(host_start, slash - host_start);
        const size_t colon = host.find(':');
        if (colon != std::string::npos) host.resize(colon);
        if (hostAllowed(host)) return true;
    }
    return false;
}

std::string urlEncodePathSegment(const std::string& utf8) {
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : utf8) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
            out.push_back((char)c);
        else {
            out.push_back('%');
            out.push_back(hex[c >> 4]);
            out.push_back(hex[c & 15]);
        }
    }
    return out;
}

std::string caBundlePath() {
#ifdef __SWITCH__
    return "romfs:/ssl/cacert.pem";
#else
    return "resources/ssl/cacert.pem";
#endif
}

}  // namespace hongguo
