#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace hongguo {

inline constexpr int kPlayerEpisodePageSize = 48;
inline constexpr float kPlayerEpisodeCellMinW = 54.f;
inline constexpr float kPlayerEpisodeCellH = 44.f;
inline constexpr float kPlayerEpisodeCellGap = 4.f;
inline constexpr float kPlayerEpisodeCellPadX = 6.f;
inline constexpr float kPlayerEpisodeCellPadY = 4.f;
inline constexpr float kPlayerEpisodeLabelFont = 20.f;

inline int episodePageCount(int episode_count, int page_size = kPlayerEpisodePageSize) {
    if (episode_count <= 0) return 1;
    return (episode_count + page_size - 1) / page_size;
}

inline int episodePageForListPosition(int list_position, int page_size = kPlayerEpisodePageSize) {
    if (list_position < 0) return 0;
    return list_position / page_size;
}

/** Content offset for a cell inside ep_panel_ (uses global getY difference; valid after layout). */
inline float episodeCellOffsetInPanel(float cell_global_y, float panel_global_y, float margin = 8.f) {
    return std::max(0.f, cell_global_y - panel_global_y - margin);
}

inline float episodeScrollOffsetClamped(float offset, float content_h, float viewport_h) {
    const float max_off = std::max(0.f, content_h - viewport_h);
    return std::min(std::max(0.f, offset), max_off);
}

/** Contiguous 1-based episode numbers only; prefer list position for real catalogs. */
inline int episodePageForIndex(int vid_index_1based, int page_size = kPlayerEpisodePageSize) {
    return episodePageForListPosition(std::max(0, vid_index_1based - 1), page_size);
}

inline int episodeColumnsForPanel(float panel_inner_width, float cell_w) {
    if (!std::isfinite(panel_inner_width) || panel_inner_width < 1.f || cell_w < 1.f) return 3;
    const float gap = kPlayerEpisodeCellGap;
    return std::clamp(static_cast<int>(std::floor((panel_inner_width + gap) / (cell_w + gap))), 3, 8);
}

inline int episodeRangeStart(int page, int page_size = kPlayerEpisodePageSize) {
    return std::max(0, page) * page_size;
}

inline int episodeRangeEnd(int page, int episode_count, int page_size = kPlayerEpisodePageSize) {
    return std::min(episode_count, episodeRangeStart(page, page_size) + page_size);
}

inline float episodeCellWidth(float panel_inner_width) {
    if (!std::isfinite(panel_inner_width) || panel_inner_width < kPlayerEpisodeCellMinW + 8.f)
        return kPlayerEpisodeCellMinW;
    const float gap = kPlayerEpisodeCellGap;
    int cols = static_cast<int>(std::floor((panel_inner_width + gap) / (kPlayerEpisodeCellMinW + gap)));
    cols = std::clamp(cols, 3, 8);
    return std::max(kPlayerEpisodeCellMinW, std::floor((panel_inner_width - gap * (cols - 1)) / cols));
}

template <typename Episode>
int episodeListPositionForVidIndex(const std::vector<Episode>& episodes, int vid_index_1based) {
    if (episodes.empty()) return -1;
    for (size_t i = 0; i < episodes.size(); ++i) {
        if (episodes[i].vid_index == vid_index_1based) return static_cast<int>(i);
    }
    return std::clamp(vid_index_1based - 1, 0, static_cast<int>(episodes.size()) - 1);
}

/** Scroll offset within ep_panel_ content (sum of sibling offsets + cell offset). */
inline float episodeCellContentOffsetY(float wrap_top_in_panel, float cell_top_in_wrap, float margin = 8.f) {
    return std::max(0.f, wrap_top_in_panel + cell_top_in_wrap - margin);
}

inline float episodeGridContentMinHeight(int rows, float cell_h = kPlayerEpisodeCellH,
                                         float row_gap = kPlayerEpisodeCellGap) {
    if (rows < 1) return cell_h;
    return static_cast<float>(rows) * cell_h + static_cast<float>(rows - 1) * row_gap;
}

}  // namespace hongguo
