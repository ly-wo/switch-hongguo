#include "hongguo/search.hpp"

#include "hongguo/router_json.hpp"

#include <regex>

namespace hongguo {

void collectSeriesFromJson(const nlohmann::json& node, std::vector<CatalogItem>& out,
                           std::unordered_set<std::string>& seen) {
    if (node.is_array()) {
        for (const auto& child : node) collectSeriesFromJson(child, out, seen);
        return;
    }
    if (!node.is_object()) return;
    const std::string sid = node.contains("series_id") ? node["series_id"].is_string() ? node["series_id"].get<std::string>()
                                                                                       : std::to_string(node["series_id"].get<int64_t>())
                                                         : "";
    std::string title;
    if (node.contains("series_name") && node["series_name"].is_string()) title = node["series_name"].get<std::string>();
    if (title.empty() && node.contains("series_title") && node["series_title"].is_string())
        title = node["series_title"].get<std::string>();
    static const std::regex digits(R"(^\d{6,}$)");
    if (std::regex_match(sid, digits) && !title.empty() && !seen.count(sid)) {
        seen.insert(sid);
        CatalogItem ci;
        ci.series_id = sid;
        ci.series_title = title;
        if (node.contains("series_cover") && node["series_cover"].is_string()) ci.cover = node["series_cover"].get<std::string>();
        ci.episode_count = node.value("episode_cnt", 0);
        ci.url = std::string(SITE_ORIGIN) + "/detail?series_id=" + sid;
        out.push_back(std::move(ci));
    }
    for (auto it = node.begin(); it != node.end(); ++it) collectSeriesFromJson(it.value(), out, seen);
}

CatalogPage parseSearchHtml(const std::string& html, const std::string& source_url) {
    CatalogPage out;
    out.source_url = source_url;
    out.page = 1;
    try {
        nlohmann::json router = readRouterData(html);
        std::unordered_set<std::string> seen;
        collectSeriesFromJson(router, out.results, seen);
        out.success = true;
        out.total = (int)out.results.size();
    } catch (const std::exception& e) {
        out.success = false;
        out.error = e.what();
    }
    return out;
}

}  // namespace hongguo
