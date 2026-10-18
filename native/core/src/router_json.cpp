#include "hongguo/router_json.hpp"

#include <string_view>

namespace hongguo {

nlohmann::json readRouterData(const std::string& html) {
    const std::string_view view(html);
    const char* markers[] = {"_ROUTER_DATA", "window._ROUTER_DATA"};
    size_t start = std::string::npos;
    for (const char* marker : markers) {
        auto pos = view.find(marker);
        if (pos != std::string_view::npos) {
            auto brace = view.find('{', pos);
            if (brace != std::string_view::npos) {
                start = brace;
                break;
            }
        }
    }
    if (start == std::string::npos) throw std::runtime_error("来源页面未返回目录数据");

    int depth = 0;
    bool quoted = false;
    bool escaped = false;
    for (size_t i = start; i < view.size(); ++i) {
        const char ch = view[i];
        if (quoted) {
            if (escaped)
                escaped = false;
            else if (ch == '\\')
                escaped = true;
            else if (ch == '"')
                quoted = false;
        } else if (ch == '"') {
            quoted = true;
        } else if (ch == '{') {
            ++depth;
        } else if (ch == '}') {
            --depth;
            if (depth == 0) return nlohmann::json::parse(std::string(view.substr(start, i - start + 1)));
        }
    }
    throw std::runtime_error("来源目录数据不完整");
}

}  // namespace hongguo
