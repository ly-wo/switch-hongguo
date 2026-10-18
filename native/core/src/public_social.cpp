#include "hongguo/public_social.hpp"

#include "hongguo/json_id.hpp"
#include "hongguo/router_json.hpp"
#include "hongguo/utf8_util.hpp"

#include <cmath>
#include <limits>
#include <sstream>

namespace hongguo {

namespace {

std::optional<int64_t> countField(const nlohmann::json& v) {
    if (v.is_null() || v.empty()) return std::nullopt;
    if (v.is_number_unsigned()) {
        const uint64_t n = v.get<uint64_t>();
        if (n > static_cast<uint64_t>(std::numeric_limits<int64_t>::max())) return std::nullopt;
        return static_cast<int64_t>(n);
    }
    if (v.is_number_integer()) {
        const int64_t n = v.get<int64_t>();
        return n >= 0 ? std::optional<int64_t>{n} : std::nullopt;
    }
    if (v.is_number_float()) {
        const double d = v.get<double>();
        // INT64_MAX rounds to 2^63 when converted to IEEE-754 double. The
        // upper bound must therefore be exclusive before the integer cast.
        if (!std::isfinite(d) || d < 0.0 || d >= 0x1p63)
            return std::nullopt;
        const int64_t n = static_cast<int64_t>(d);
        return n >= 0 ? std::optional<int64_t>{n} : std::nullopt;
    }
    if (v.is_string()) {
        try {
            const std::string text = v.get<std::string>();
            size_t consumed = 0;
            const int64_t n = std::stoll(text, &consumed);
            if (consumed != text.size()) return std::nullopt;
            return n >= 0 ? std::optional<int64_t>{n} : std::nullopt;
        } catch (...) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

std::optional<double> ratingField(const nlohmann::json& v) {
    if (v.is_null() || !v.is_number()) return std::nullopt;
    const double d = v.get<double>();
    if (!std::isfinite(d) || d < 0.0 || d > 10.0) return std::nullopt;
    return d;
}

std::vector<PublicReview> parseReviews(const nlohmann::json& block) {
    std::vector<PublicReview> out;
    if (!block.is_object()) return out;
    const auto& items =
        block.contains("reviews") && block["reviews"].is_array() ? block["reviews"] : nlohmann::json::array();
    for (const auto& item : items) {
        if (!item.is_object()) continue;
        if (!item.contains("content") || !item["content"].is_string()) continue;
        const std::string content = utf8TruncateChars(item["content"].get<std::string>(), 2000);
        if (content.empty()) continue;
        PublicReview r;
        if (item.contains("user_name") && item["user_name"].is_string())
            r.author = utf8TruncateChars(item["user_name"].get<std::string>(), 200);
        r.content = content;
        if (item.contains("digg_count")) r.likes = countField(item["digg_count"]);
        if (item.contains("rating")) {
            if (auto c = countField(item["rating"]); c && *c <= 10) r.rating = static_cast<int>(*c);
        }
        out.push_back(std::move(r));
        if (out.size() >= 50) break;
    }
    return out;
}

bool loaderEntrySuccess(const nlohmann::json& entry) {
    if (!entry.contains("isSuccess")) return true;
    const auto& f = entry["isSuccess"];
    if (f.is_boolean()) return f.get<bool>();
    return true;
}

}  // namespace

PublicSocialDetails parsePublicDetailsFromHtml(const std::string& html, const std::string& series_id,
                                               const std::string& vid) {
    PublicSocialDetails out;
    out.series_id = series_id;
    out.episode_id = vid;
    out.source_notice = "官网仅提供本集部分评论预览；更多请到红果短剧 App 查看。";
    out.source_limited = true;
    if (series_id.empty()) {
        out.error = "缺少剧集 ID";
        return out;
    }
    if (vid.empty()) {
        out.error = "缺少分集 ID";
        return out;
    }
    try {
        const nlohmann::json router = readRouterData(html);
        const nlohmann::json* data = nullptr;
        if (router.contains("loaderData") && router["loaderData"].is_object()) {
            for (auto it = router["loaderData"].begin(); it != router["loaderData"].end(); ++it) {
                if (!it.value().is_object()) continue;
                if (!it.value().contains("seriesDetail")) continue;
                if (!loaderEntrySuccess(it.value())) continue;
                data = &it.value();
                break;
            }
        }
        if (!data) {
            out.error = "来源页面未返回公开剧集信息";
            return out;
        }
        const auto& series_detail = (*data)["seriesDetail"];
        if (!jsonIdEquals(series_detail, "series_id", series_id)) {
            out.error = "来源页面剧集不匹配";
            return out;
        }
        if (!data->contains("vid") || !jsonIdEquals(*data, "vid", vid)) {
            out.error = "来源页面分集不匹配";
            return out;
        }
        if (data->contains("seriesSocialInfo") && (*data)["seriesSocialInfo"].is_object()) {
            const auto& social = (*data)["seriesSocialInfo"];
            if (social.contains("rating")) out.rating = ratingField(social["rating"]);
            if (social.contains("rating_count")) out.rating_count = countField(social["rating_count"]);
            if (social.contains("series_like_count")) out.like_count = countField(social["series_like_count"]);
        }
        if (data->contains("episodeSocialInfo") && (*data)["episodeSocialInfo"].is_object()) {
            const auto& ep = (*data)["episodeSocialInfo"];
            if (ep.contains("reviews") && ep["reviews"].is_object()) {
                const auto& rev = ep["reviews"];
                out.episode_reviews = parseReviews(rev);
                out.episode_review_total = countField(rev.value("total_count", nlohmann::json()));
            }
        }
        out.success = true;
    } catch (const std::exception& e) {
        out.error = e.what();
    }
    return out;
}

std::string formatPlaybackTime(int64_t seconds) {
    if (seconds < 0) seconds = 0;
    const int64_t m = seconds / 60;
    const int64_t s = seconds % 60;
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", static_cast<int>(m), static_cast<int>(s));
    return buf;
}

}  // namespace hongguo
