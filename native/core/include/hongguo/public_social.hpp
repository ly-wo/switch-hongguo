#pragma once

#include <optional>
#include <string>
#include <vector>

namespace hongguo {

struct PublicReview {
    std::string author;
    std::string content;
    std::optional<int64_t> likes;
    std::optional<int> rating;
};

struct PublicSocialDetails {
    bool success{false};
    std::string error;
    std::string series_id;
    std::string episode_id;
    std::optional<double> rating;
    std::optional<int64_t> rating_count;
    std::optional<int64_t> like_count;
    std::vector<PublicReview> episode_reviews;
    std::optional<int64_t> episode_review_total;
    bool source_limited{true};
    std::string source_notice;
};

/** Parse SSR public social block from player/detail HTML (hongguo-drama public-details.js). */
PublicSocialDetails parsePublicDetailsFromHtml(const std::string& html, const std::string& series_id,
                                               const std::string& vid);

std::string formatPlaybackTime(int64_t seconds);

}  // namespace hongguo
