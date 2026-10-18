#include "hongguo/html_scan.hpp"

#include <cctype>

namespace hongguo {

std::vector<std::string> extractLdJsonBlocks(const std::string& html) {
    std::vector<std::string> out;
    size_t pos = 0;
    while (pos < html.size()) {
        pos = html.find("<script", pos);
        if (pos == std::string::npos) break;
        const size_t tag_end = html.find('>', pos);
        if (tag_end == std::string::npos) break;
        const std::string tag = html.substr(pos, tag_end - pos + 1);
        if (tag.find("ld+json") == std::string::npos) {
            pos = tag_end + 1;
            continue;
        }
        const size_t body_start = tag_end + 1;
        const size_t close = html.find("</script", body_start);
        if (close == std::string::npos) break;
        out.push_back(html.substr(body_start, close - body_start));
        pos = close + 8;
    }
    return out;
}

std::string pickJsonStringLinear(const std::string& html, const std::string& key) {
    const std::string needle = "\"" + key + "\"";
    size_t pos = 0;
    while ((pos = html.find(needle, pos)) != std::string::npos) {
        pos += needle.size();
        while (pos < html.size() && std::isspace((unsigned char)html[pos])) ++pos;
        if (pos >= html.size() || html[pos] != ':') continue;
        ++pos;
        while (pos < html.size() && std::isspace((unsigned char)html[pos])) ++pos;
        if (pos >= html.size() || html[pos] != '"') continue;
        ++pos;
        std::string out;
        for (; pos < html.size(); ++pos) {
            char c = html[pos];
            if (c == '"') break;
            if (c == '\\' && pos + 1 < html.size()) {
                out.push_back(html[++pos]);
                continue;
            }
            out.push_back(c);
        }
        return out;
    }
    return "";
}

}  // namespace hongguo
