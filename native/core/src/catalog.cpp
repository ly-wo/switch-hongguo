#include "hongguo/catalog.hpp"

#include "hongguo/json_id.hpp"
#include "hongguo/router_json.hpp"

#include <algorithm>
#include <cctype>
#include <regex>
#include <set>
#include <unordered_set>

namespace hongguo {

namespace {

bool validId(const std::string& id) {
    static const std::regex digits(R"(^\d{6,}$)");
    return std::regex_match(id, digits);
}

std::string jsonString(const nlohmann::json& item, const char* key) {
    return item.contains(key) && item[key].is_string() ? item[key].get<std::string>() : "";
}

void readPublicMetadata(const nlohmann::json& item, CatalogItem& out) {
    out.episode_label = jsonString(item, "episode_right_text");
    if (std::regex_match(out.episode_label, std::regex(R"(^\s*(全\s*\d+\s*集|已完结|完结)\s*$)")))
        out.completion = CatalogCompletion::Completed;
    else if (std::regex_search(out.episode_label, std::regex(R"(连载|更新至\s*\d+\s*集)")))
        out.completion = CatalogCompletion::Ongoing;
    else
        out.completion = CatalogCompletion::Unknown;
    if (item.contains("tags") && item["tags"].is_array()) {
        for (const auto& tag : item["tags"]) {
            if (tag.is_string()) out.tags.push_back(tag.get<std::string>());
            if (out.tags.size() >= 4) break;
        }
    }
}

void appendUtf8(std::string& out, uint32_t code) {
    if (code <= 0x7f) out.push_back(static_cast<char>(code));
    else if (code <= 0x7ff) {
        out.push_back(static_cast<char>(0xc0 | (code >> 6)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
    } else if (code <= 0xffff) {
        out.push_back(static_cast<char>(0xe0 | (code >> 12)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
    } else if (code <= 0x10ffff) {
        out.push_back(static_cast<char>(0xf0 | (code >> 18)));
        out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (code & 0x3f)));
    }
}

std::string decodeHtml(std::string text) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        if (text[i] != '&') {
            out.push_back(text[i++]);
            continue;
        }
        const size_t semi = text.find(';', i + 1);
        if (semi == std::string::npos || semi - i > 12) {
            out.push_back(text[i++]);
            continue;
        }
        const std::string key = text.substr(i + 1, semi - i - 1);
        if (key == "quot") out.push_back('"');
        else if (key == "apos") out.push_back('\'');
        else if (key == "amp") out.push_back('&');
        else if (key == "lt") out.push_back('<');
        else if (key == "gt") out.push_back('>');
        else if (key.size() > 1 && key[0] == '#') {
            try {
                appendUtf8(out, static_cast<uint32_t>(
                                    std::stoul(key.substr(key[1] == 'x' || key[1] == 'X' ? 2 : 1), nullptr,
                                               key[1] == 'x' || key[1] == 'X' ? 16 : 10)));
            } catch (...) {
                out.append(text, i, semi - i + 1);
            }
        } else {
            out.append(text, i, semi - i + 1);
        }
        i = semi + 1;
    }
    return out;
}

std::string textContent(const std::string& html) {
    return std::regex_replace(decodeHtml(std::regex_replace(html, std::regex(R"(<[^>]*>)"), " ")),
                              std::regex(R"(\s+)"), " ");
}

nlohmann::json streamedRankingData(const std::string& html, const std::string& rank_id) {
    size_t cursor = 0;
    while ((cursor = html.find("<script", cursor)) != std::string::npos) {
        const size_t tag_end = html.find('>', cursor + 7);
        if (tag_end == std::string::npos) break;
        const std::string attrs = html.substr(cursor + 7, tag_end - cursor - 7);
        cursor = tag_end + 1;
        if (attrs.find("mergeLoaderData") == std::string::npos) continue;
        const size_t name = attrs.find("data-fn-args");
        if (name == std::string::npos) continue;
        const size_t equals = attrs.find('=', name + 12);
        if (equals == std::string::npos) continue;
        const size_t quote_pos = attrs.find_first_of("\"'", equals + 1);
        if (quote_pos == std::string::npos) continue;
        const char quote = attrs[quote_pos];
        const size_t quote_end = attrs.find(quote, quote_pos + 1);
        if (quote_end == std::string::npos) continue;
        try {
            const auto args = nlohmann::json::parse(
                decodeHtml(attrs.substr(quote_pos + 1, quote_end - quote_pos - 1)));
            if (!args.is_array() || args.size() < 2 || !args[0].is_string() ||
                args[0].get<std::string>() != "rank_" + rank_id + "/page" || !args[1].is_array())
                continue;
            for (const auto& entry : args[1]) {
                if (!entry.is_object() || entry.value("key", "") != "content" ||
                    entry.value("routerDataFnName", "") != "p" || !entry.contains("routerDataFnArgs") ||
                    !entry["routerDataFnArgs"].is_array() || entry["routerDataFnArgs"].empty() ||
                    !entry["routerDataFnArgs"][0].is_string())
                    continue;
                return nlohmann::json::parse(entry["routerDataFnArgs"][0].get<std::string>());
            }
        } catch (...) {
        }
    }
    return {};
}

bool appendRankItem(const nlohmann::json& item, std::unordered_set<std::string>& seen, CatalogPage& out) {
    auto id = jsonIdString(item, "seriesId");
    if (!id) id = jsonIdString(item, "series_id");
    const std::string title = jsonString(item, "title").empty() ? jsonString(item, "series_name")
                                                                : jsonString(item, "title");
    int rank = 0;
    if (item.contains("rank") && item["rank"].is_number_integer()) rank = item["rank"].get<int>();
    if (!id || !validId(*id) || title.empty() || rank < 1 || !seen.insert(*id).second) return false;
    CatalogItem ci;
    ci.series_id = *id;
    ci.series_title = title;
    ci.rank = rank;
    ci.cover = jsonString(item, "cover");
    ci.heat = jsonString(item, "heatText");
    if (item.contains("episodeVids") && item["episodeVids"].is_array())
        ci.episode_count = static_cast<int>(item["episodeVids"].size());
    readPublicMetadata(item, ci);
    ci.url = std::string(SITE_ORIGIN) + "/detail?series_id=" + ci.series_id;
    out.results.push_back(std::move(ci));
    return true;
}

}  // namespace

CatalogPage parseCatalogHtml(const std::string& html, const std::string& category, int page,
                             const std::string& source_url) {
    CatalogPage out;
    out.source_url = source_url;
    out.page = page;
    if (category == "comic") {
        out.success = true;
        out.unsupported = true;
        out.empty_message = "漫画为图文内容，本移植不支持视频播放。";
        return out;
    }
    nlohmann::json router = readRouterData(html);
    nlohmann::json data;
    if (router.contains("loaderData")) {
        for (auto& [k, v] : router["loaderData"].items()) {
            if (v.is_object() && v.contains("categoryRoute") &&
                v["categoryRoute"].value("contentType", "") == category) {
                data = v;
                break;
            }
        }
    }
    if (data.is_null() || data.value("isSuccess", true) == false || !data.contains("recommendList") ||
        !data["recommendList"].is_array()) {
        out.success = false;
        out.error = "来源目录暂不可用";
        return out;
    }
    std::unordered_set<std::string> seen;
    for (const auto& item : data["recommendList"]) {
        const auto sid_value = jsonIdString(item, "series_id");
        if (!sid_value || !validId(*sid_value)) continue;
        const std::string sid = *sid_value;
        const std::string title = item.value("series_name", "");
        if (title.empty()) continue;
        if (seen.count(sid)) continue;
        seen.insert(sid);
        CatalogItem ci;
        ci.series_id = sid;
        ci.series_title = title;
        ci.cover = item.value("series_cover", "");
        ci.episode_count = item.value("episode_cnt", 0);
        readPublicMetadata(item, ci);
        ci.url = std::string(SITE_ORIGIN) + "/detail?series_id=" + sid;
        out.results.push_back(std::move(ci));
    }
    if (data.contains("selectorList") && data["selectorList"].is_array()) {
        std::unordered_set<std::string> genre_seen;
        for (const auto& row : data["selectorList"]) {
            if (!row.is_object() || !row.contains("items") || !row["items"].is_array()) continue;
            for (const auto& item : row["items"]) {
                const std::string slug = jsonString(item, "selector_item_id");
                const std::string label = jsonString(item, "show_name");
                if (!std::regex_match(slug, std::regex(R"(^[a-z0-9-]+$)")) || label.empty() ||
                    !genre_seen.insert(slug).second)
                    continue;
                out.genres.push_back({slug, label});
            }
        }
    }
    out.success = true;
    if (data.contains("pagination")) {
        out.page = data["pagination"].value("pageNum", page);
        out.total = data["pagination"].value("total", 0);
        out.total_pages = data["pagination"].value("totalPages", 0);
    }
    return out;
}

CatalogPage parseRankHtml(const std::string& html, const std::string& rank_id, int page,
                          const std::string& source_url) {
    CatalogPage out;
    out.source_url = source_url;
    out.page = page;
    nlohmann::json data = streamedRankingData(html, rank_id);
    if (data.is_null() || data.empty()) {
        try {
            nlohmann::json router = readRouterData(html);
            if (router.contains("loaderData")) {
                for (auto& [k, v] : router["loaderData"].items()) {
                    if (v.is_object() && v.contains("rankList") && v["rankList"].is_array()) {
                        data = v;
                        break;
                    }
                }
            }
        } catch (...) {
        }
    }
    std::unordered_set<std::string> seen;
    if (data.is_object() && data.value("isSuccess", true) != false && data.contains("rankList") &&
        data["rankList"].is_array()) {
        for (const auto& item : data["rankList"])
            if (item.is_object()) appendRankItem(item, seen, out);
    }
    if (out.results.empty()) {
        static const std::regex headings(
            R"(<h2\b[^>]*\bid=["']rank-title-(\d+)["'][^>]*>([\s\S]*?)</h2>)", std::regex::icase);
        static const std::regex rankSpan(R"(<span\b[^>]*>\s*(\d+)\s*</span>)", std::regex::icase);
        static const std::regex cover(R"re(<img\b[^>]*\bsrc=(?:"([^"]*)"|'([^']*)'))re",
                                      std::regex::icase);
        size_t article_cursor = 0;
        while ((article_cursor = html.find("<article", article_cursor)) != std::string::npos) {
            const size_t body = html.find('>', article_cursor + 8);
            const size_t close = body == std::string::npos ? std::string::npos : html.find("</article>", body + 1);
            if (body == std::string::npos || close == std::string::npos) break;
            const std::string article = html.substr(body + 1, close - body - 1);
            article_cursor = close + 10;
            std::smatch heading;
            if (!std::regex_search(article, heading, headings) ||
                article.find("/detail?series_id=" + heading[1].str()) == std::string::npos)
                continue;
            std::smatch rank_match;
            std::smatch cover_match;
            std::regex_search(article, rank_match, rankSpan);
            std::regex_search(article, cover_match, cover);
            nlohmann::json item = {{"seriesId", heading[1].str()},
                                   {"title", textContent(heading[2].str())},
                                   {"rank", rank_match.empty() ? 0 : std::stoi(rank_match[1].str())},
                                   {"cover", cover_match.empty()
                                                 ? ""
                                                 : decodeHtml(cover_match[1].matched ? cover_match[1].str()
                                                                                    : cover_match[2].str())}};
            appendRankItem(item, seen, out);
        }
    }
    out.success = !out.results.empty();
    if (!out.success) out.error = "榜单暂无内容";
    if (data.is_object() && data.contains("pagination")) {
        out.page = data["pagination"].value("pageNum", page);
        out.total_pages = data["pagination"].value("totalPages", 0);
    }
    if (out.total_pages <= 0) {
        static const std::regex current(R"(aria-current=["']page["'][^>]*>\s*(\d+))", std::regex::icase);
        static const std::regex pages(R"(href=["'][^"']*\?page=(\d+)[^"']*["'])", std::regex::icase);
        std::smatch current_match;
        if (std::regex_search(html, current_match, current)) out.page = std::stoi(current_match[1].str());
        out.total_pages = out.page;
        for (std::sregex_iterator it(html.begin(), html.end(), pages), end; it != end; ++it)
            out.total_pages = std::max(out.total_pages, std::stoi((*it)[1].str()));
    }
    return out;
}

}  // namespace hongguo
