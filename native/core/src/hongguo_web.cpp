#include "hongguo/hongguo_web.hpp"

#include "hongguo/html_scan.hpp"
#include "hongguo/json_id.hpp"
#include "hongguo/media_guard.hpp"
#include "hongguo/router_json.hpp"
#include "hongguo/url_util.hpp"

#include <cctype>
#include <algorithm>
#include <cstring>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <vector>

namespace hongguo {

static const std::string WEB_REFERER = std::string(SITE_ORIGIN) + "/";
static const std::string WEB_UA =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/122.0.0.0 Safari/537.36";

std::string normalizeVideoUrl(std::string raw) {
    for (size_t i = 0; i + 5 < raw.size(); ++i) {
        if (raw.compare(i, 6, "\\u002F") == 0) raw.replace(i, 6, "/");
        if (raw.compare(i, 6, "\\u0026") == 0) raw.replace(i, 6, "&");
    }
    size_t p = 0;
    while ((p = raw.find("&amp;", p)) != std::string::npos) raw.replace(p, 5, "&");
    while (!raw.empty() && (raw.back() == '?' || raw.back() == '&')) raw.pop_back();
    return raw;
}

static std::string urlPathOnly(const std::string& href) {
    std::string path = href;
    const size_t q = path.find('?');
    if (q != std::string::npos) path.resize(q);
    const size_t h = path.find('#');
    if (h != std::string::npos) path.resize(h);
    return path;
}

bool contentUrlMatchesVid(const std::string& href, const std::string& vid) {
    const std::string path = urlPathOnly(href);
    const std::string needle = "/video/public/" + vid + "/";
    if (path.find(needle) != std::string::npos) return true;
    const std::string suffix = "/" + vid + ".mp4";
    if (path.size() >= suffix.size() && path.compare(path.size() - suffix.size(), suffix.size(), suffix) == 0)
        return true;
    return false;
}

static bool pathIsPlayerRef(const std::string& path, const std::string& actual_sid, const std::string& vid) {
    std::string p = path;
    while (p.size() > 1 && p.back() == '/') p.pop_back();
    const std::string with_vid = "/player/" + actual_sid + "/" + vid;
    const std::string sid_only = "/player/" + actual_sid;
    return p == with_vid || p == sid_only;
}

bool matchesPlayerRef(const std::string& value, const std::string& actual_sid, const std::string& vid) {
    std::string base = value;
    const auto hash = base.find('#');
    if (hash != std::string::npos) base = base.substr(0, hash);
    if (base.find("http://") == 0 || base.find("https://") == 0) {
        if (!isHongguoSiteUrl(base)) return false;
        const size_t scheme_end = base.find("://");
        const size_t path_start = base.find('/', scheme_end + 3);
        const std::string path = path_start == std::string::npos ? "/" : base.substr(path_start);
        return pathIsPlayerRef(path, actual_sid, vid);
    }
    if (base.empty() || base[0] != '/') base = "/" + base;
    return pathIsPlayerRef(base, actual_sid, vid);
}

static bool jsonIsVideoObjectType(const nlohmann::json& video) {
    if (!video.contains("@type")) return false;
    const auto& t = video["@type"];
    if (t.is_string()) return t.get<std::string>() == "VideoObject";
    if (t.is_array()) {
        for (const auto& e : t) {
            if (e.is_string() && e.get<std::string>() == "VideoObject") return true;
        }
    }
    return false;
}

bool validatePlayerRouter(const nlohmann::json& data, const std::string& vid, const std::string& sid) {
    if (!data.is_object()) return false;
    if (data.contains("isSuccess") && data["isSuccess"].is_boolean() && data["isSuccess"] == false) return false;
    auto actual_sid = jsonIdString(data, "series_id");
    if (!actual_sid || actual_sid->empty()) return false;
    for (char c : *actual_sid)
        if (c < '0' || c > '9') return false;
    auto data_vid = jsonIdString(data, "vid");
    if (!data_vid || *data_vid != vid) return false;
    if (!sid.empty() && *actual_sid != sid) return false;
    if (!data.contains("seriesDetail") || !data["seriesDetail"].is_object()) return false;
    auto detail_sid = jsonIdString(data["seriesDetail"], "series_id");
    if (!detail_sid || *detail_sid != *actual_sid) return false;
    if (!data.contains("publicVideoSeo") || !data["publicVideoSeo"].is_object()) return false;
    const auto& seo = data["publicVideoSeo"];
    if (!seo.contains("available") || !seo["available"].is_boolean() || seo["available"] != true) return false;
    if (!jsonIdEquals(seo, "itemId", vid)) return false;
    if (!jsonIdEquals(seo, "seriesId", *actual_sid)) return false;
    return true;
}

std::optional<PlayResult> parsePlayFromPlayerHtml(const std::string& html, const std::string& vid,
                                                  const std::string& sid) {
    nlohmann::json router;
    try {
        router = readRouterData(html);
    } catch (...) {
        return std::nullopt;
    }
    if (!router.is_object() || !router.contains("loaderData") || !router["loaderData"].is_object()) return std::nullopt;
    const std::string route_key = "player_(series_id)/(vid)/page";
    if (!router["loaderData"].contains(route_key)) return std::nullopt;
    const auto& data = router["loaderData"][route_key];
    if (!validatePlayerRouter(data, vid, sid)) return std::nullopt;
    auto actual_sid = jsonIdString(data, "series_id");
    if (!actual_sid) return std::nullopt;

    for (const auto& body : extractLdJsonBlocks(html)) {
        nlohmann::json video;
        try {
            video = nlohmann::json::parse(body);
        } catch (...) {
            continue;
        }
        if (!video.is_object() || !jsonIsVideoObjectType(video)) continue;
        auto url_field = video.contains("url") ? jsonIdString(video, "url") : std::nullopt;
        if (!url_field || !matchesPlayerRef(*url_field, *actual_sid, vid)) continue;
        if (video.contains("@id") && !video["@id"].is_null()) {
            auto id_field = jsonIdString(video, "@id");
            if (id_field && !matchesPlayerRef(*id_field, *actual_sid, vid)) continue;
        }
        std::string content;
        if (video.contains("contentUrl") && video["contentUrl"].is_string())
            content = normalizeVideoUrl(video["contentUrl"].get<std::string>());
        else
            continue;
        if (!contentUrlMatchesVid(content, vid)) continue;
        if (!isPublicMediaUrl(content)) continue;
        PlayResult r;
        r.url = content;
        r.vid = vid;
        r.referer = WEB_REFERER;
        r.user_agent = WEB_UA;
        return r;
    }
    return std::nullopt;
}

static std::vector<std::string> parseVidListLinear(const std::string& html) {
    const std::string key = "\"vid_list\"";
    const size_t pos = html.find(key);
    if (pos == std::string::npos) return {};
    const size_t arr = html.find('[', pos);
    if (arr == std::string::npos) return {};
    const size_t end = html.find(']', arr);
    if (end == std::string::npos) return {};
    std::vector<std::string> out;
    std::string chunk = html.substr(arr + 1, end - arr - 1);
    size_t i = 0;
    while (i < chunk.size()) {
        while (i < chunk.size() && (chunk[i] == ' ' || chunk[i] == ',')) ++i;
        if (i >= chunk.size()) break;
        if (chunk[i] != '"') {
            size_t j = i;
            while (j < chunk.size() && chunk[j] != ',') ++j;
            std::string num = chunk.substr(i, j - i);
            while (!num.empty() && (num.back() == ' ')) num.pop_back();
            if (!num.empty() && std::all_of(num.begin(), num.end(), ::isdigit)) out.push_back(num);
            i = j + 1;
            continue;
        }
        ++i;
        std::string id;
        while (i < chunk.size() && chunk[i] != '"') id.push_back(chunk[i++]);
        if (i < chunk.size()) ++i;
        if (!id.empty() && std::all_of(id.begin(), id.end(), ::isdigit)) out.push_back(id);
    }
    return out;
}

static std::string metaDescription(const std::string& html) {
    const size_t name = html.find("name=\"description\"");
    if (name == std::string::npos) return "";
    const size_t tag_end = html.find('>', name);
    const size_t content = html.find("content=\"", name);
    if (content == std::string::npos || (tag_end != std::string::npos && content > tag_end)) return "";
    const size_t start = content + 9;
    const size_t end = html.find('"', start);
    if (end == std::string::npos || (tag_end != std::string::npos && end > tag_end)) return "";
    std::string value = html.substr(start, end - start);
    size_t pos = 0;
    while ((pos = value.find("&amp;", pos)) != std::string::npos) value.replace(pos, 5, "&");
    while ((pos = value.find("&quot;", pos)) != std::string::npos) value.replace(pos, 6, "\"");
    return value;
}

SeriesDetail parseEpisodeListFromHtml(const std::string& html, const std::string& series_id) {
    SeriesDetail out;
    out.series_id = series_id;
    out.series_title = pickJsonStringLinear(html, "series_name");
    if (out.series_title.empty()) out.series_title = "未命名短剧";
    out.cover = pickJsonStringLinear(html, "series_cover");
    out.synopsis = metaDescription(html);
    try {
        const auto router = readRouterData(html);
        if (router.contains("loaderData") && router["loaderData"].is_object()) {
            for (const auto& [key, loader] : router["loaderData"].items()) {
                if (!loader.is_object() || !loader.contains("seriesDetail") ||
                    !loader["seriesDetail"].is_object())
                    continue;
                const auto& detail = loader["seriesDetail"];
                if (!jsonIdEquals(detail, "series_id", series_id)) continue;
                for (const char* field : {"series_desc", "series_abstract", "description"}) {
                    if (detail.contains(field) && detail[field].is_string() && !detail[field].get<std::string>().empty()) {
                        out.synopsis = detail[field].get<std::string>();
                        break;
                    }
                }
                if (detail.contains("tags") && detail["tags"].is_array()) {
                    for (const auto& tag : detail["tags"]) {
                        if (tag.is_string()) out.tags.push_back(tag.get<std::string>());
                        if (out.tags.size() >= 6) break;
                    }
                }
                break;
            }
        }
    } catch (...) {
    }
    auto vids = parseVidListLinear(html);
    if (vids.empty()) throw std::runtime_error("官网页面未找到分集数据");
    int accessible = 0;
    const std::string acc_key = "\"accessible_episode_cnt\"";
    const size_t ap = html.find(acc_key);
    if (ap != std::string::npos) {
        const size_t colon = html.find(':', ap);
        if (colon != std::string::npos) {
            size_t j = colon + 1;
            while (j < html.size() && (html[j] == ' ')) ++j;
            accessible = 0;
            while (j < html.size() && html[j] >= '0' && html[j] <= '9') {
                accessible = accessible * 10 + (html[j] - '0');
                ++j;
            }
        }
    }
    const int web_cap = accessible > 0 ? std::min(accessible, (int)vids.size()) : (int)vids.size();
    for (size_t i = 0; i < vids.size(); ++i) {
        EpisodeItem ep;
        ep.vid = vids[i];
        ep.vid_index = (int)i + 1;
        ep.series_id = series_id;
        ep.web_available = (int)i < web_cap;
        out.episodes.push_back(std::move(ep));
    }
    out.total = (int)out.episodes.size();
    return out;
}

std::string resolveSeriesIdInput(const std::string& input) {
    std::string trimmed;
    for (char c : input) {
        if (trimmed.empty() && (c == ' ' || c == '\t' || c == '\n' || c == '\r')) continue;
        trimmed.push_back(c);
    }
    while (!trimmed.empty() && (trimmed.back() == ' ' || trimmed.back() == '\t')) trimmed.pop_back();
    if (trimmed.size() >= 6 && trimmed.size() <= 30) {
        bool all_digit = true;
        for (char c : trimmed)
            if (c < '0' || c > '9') all_digit = false;
        if (all_digit) return trimmed;
    }
    size_t http = trimmed.find("http://");
    if (http == std::string::npos) http = trimmed.find("https://");
    if (http != std::string::npos) {
        const std::string url = trimmed.substr(http);
        if (!isHongguoSiteUrl(url)) throw std::runtime_error("请输入有效的剧集 ID 或红果分享链接");
        const size_t q = url.find('?');
        if (q != std::string::npos) {
            const std::string query = url.substr(q + 1);
            for (const char* key : {"video_series_id=", "series_id="}) {
                const size_t k = query.find(key);
                if (k == std::string::npos) continue;
                size_t v = k + strlen(key);
                std::string id;
                while (v < query.size() && query[v] != '&') id.push_back(query[v++]);
                if (id.size() >= 6 && id.size() <= 30) return id;
            }
        }
        const size_t scheme_end = url.find("://");
        const size_t path_start = url.find('/', scheme_end + 3);
        if (path_start != std::string::npos) {
            const std::string path = url.substr(path_start);
            const std::string prefix = "/player/";
            if (path.find(prefix) == 0) {
                size_t i = prefix.size();
                std::string id;
                while (i < path.size() && path[i] >= '0' && path[i] <= '9') id.push_back(path[i++]);
                if (id.size() >= 6) return id;
            }
        }
    }
    throw std::runtime_error("请输入有效的剧集 ID 或红果分享链接");
}

}  // namespace hongguo
