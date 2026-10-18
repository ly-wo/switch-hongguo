#pragma once

#include <string>
#include <vector>

namespace hongguo {

inline constexpr const char* SITE_ORIGIN = "https://hongguoduanju.com";

struct EpisodeItem {
    std::string vid;
    int vid_index{0};
    std::string series_id;
    bool web_available{true};
};

struct SeriesDetail {
    std::string series_id;
    std::string series_title;
    std::string cover;
    std::string synopsis;
    std::vector<std::string> tags;
    int total{0};
    std::vector<EpisodeItem> episodes;
};

enum class CatalogCompletion { Unknown, Completed, Ongoing };

struct GenreOption {
    std::string slug;
    std::string label;
};

struct CatalogItem {
    std::string series_id;
    std::string series_title;
    std::string cover;
    int episode_count{0};
    std::vector<std::string> tags;
    std::string episode_label;
    CatalogCompletion completion{CatalogCompletion::Unknown};
    int rank{0};
    std::string heat;
    std::string url;
};

struct CatalogPage {
    bool success{false};
    std::string error;
    std::vector<CatalogItem> results;
    int page{1};
    int total{0};
    int total_pages{0};
    std::vector<GenreOption> genres;
    std::string source_url;
    bool unsupported{false};
    std::string empty_message;
};

struct PlayResult {
    std::string url;
    std::string source{"web"};
    std::string vid;
    std::string referer;
    std::string user_agent;
};

}  // namespace hongguo
