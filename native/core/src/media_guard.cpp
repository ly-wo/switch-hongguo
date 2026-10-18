#include "hongguo/media_guard.hpp"

#include <algorithm>
#include <cctype>
#include <regex>

namespace hongguo {

static std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

bool isPublicMediaUrl(const std::string& value) {
    static const std::regex urlRe(R"(^(https?):\/\/([^\/@?#]+))", std::regex::icase);
    std::smatch m;
    if (!std::regex_search(value, m, urlRe)) return false;
    const std::string host = lower(m[2].str());
    if (host.find('@') != std::string::npos) return false;
    if (host == "127.0.0.1" || host == "::1" || host == "localhost") return false;
    if (host.find('.') == std::string::npos) return false;
    static const std::regex badHost(R"((^|\.)(localhost|local|internal|lan|home)$)");
    if (std::regex_search(host, badHost)) return false;
    return true;
}

}  // namespace hongguo
