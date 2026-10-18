#pragma once

#include "hongguo/orientation_mapping.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>
#include <yoga/Yoga.h>

namespace hongguo {

inline constexpr float kMainSidebarWidth = 176.f;
inline constexpr float kCatalogPosterWidth = 142.f;
inline constexpr float kCatalogPosterPadding = 6.f;
inline constexpr float kCatalogPosterContentWidth = kCatalogPosterWidth - 2.f * kCatalogPosterPadding;
inline constexpr float kCatalogPosterImageHeight = 174.f;
inline constexpr float kCatalogPosterTitleHeight = 54.f;
inline constexpr float kCatalogPosterMetaHeight = 30.f;
inline constexpr float kCatalogPosterCardHeight =
    2.f * kCatalogPosterPadding + kCatalogPosterImageHeight + kCatalogPosterTitleHeight +
    kCatalogPosterMetaHeight;
inline constexpr float kCompactButtonHeight = 44.f;
inline constexpr float kCompactButtonPaddingY = 8.f;
inline constexpr float kCompactButtonPaddingX = 12.f;
inline constexpr float kCompactButtonTextHeight = 18.f;
inline constexpr float kFilterChipGap = 4.f;
/** Representative min width for compact filter chips in Yoga wrap tests (matches styled buttons). */
inline constexpr float kFilterChipMinWidth = 96.f;
inline constexpr float kRankChipMinWidth = 132.f;
inline constexpr float kAppletHeaderHeight = 88.f;
inline constexpr float kAppletFooterHeight = 73.f;
inline constexpr float kDetailRecommendationsWidth = 176.f;
inline constexpr float kDetailRecommendationsPortraitHeight = 220.f;

struct MainHomeLayoutMetrics {
    float body_height{0.f};
    float catalog_width{0.f};
    float first_row_bottom{0.f};
    int catalog_columns{1};
    bool complete_first_row_visible{false};
    int filter_chip_lines{1};
    int rank_chip_lines{1};
};

struct MainShellYogaNodes {
    YGNodeRef root{nullptr};
    YGNodeRef sidebar{nullptr};
    YGNodeRef content{nullptr};
};

void applyYogaWrapRow(YGNodeRef node, float row_gap = kFilterChipGap);
int yogaWrapRowLineCount(float container_width, float row_gap, const std::vector<float>& child_widths);
float catalogPanelFallbackWidth(float content_width, float content_height);
void applyMainNavYoga(YGNodeRef nav, bool portrait, float content_width);
void applyMainNavButtonYoga(const std::vector<YGNodeRef>& nav_buttons, YGNodeRef orientation_button,
                            bool portrait);
void applyMainShellYoga(const MainShellYogaNodes& nodes, float content_width, float content_height);
/** Yoga-only detail body shell (episodes + recommendations). Does not invalidate or recalculate layout. */
void applyDetailBodyYoga(YGNodeRef body, YGNodeRef recommendations, bool portrait);

inline int catalogColumnsForWidth(float content_width, float poster_width, int max_columns) {
    if (!std::isfinite(content_width) || content_width < 1.f) content_width = 1080.f;
    const float cell = std::max(1.f, poster_width + 20.f);
    return std::clamp(static_cast<int>(std::floor(content_width / cell)), 1, std::max(1, max_columns));
}

inline MainHomeLayoutMetrics mainHomeLayoutForWindow(float window_width, float window_height,
                                                     bool applet_header_visible, bool continue_visible) {
    MainHomeLayoutMetrics out;
    const bool portrait = isPortraitLogicalLayout(window_width, window_height);
    out.body_height =
        std::max(0.f, window_height - (applet_header_visible ? kAppletHeaderHeight : 0.f) - kAppletFooterHeight);
    const float horizontal_inset = 2.f * (8.f + 4.f + 10.f + 4.f + 4.f);
    const float sidebar = portrait ? 0.f : kMainSidebarWidth;
    out.catalog_width = std::max(0.f, window_width - sidebar - horizontal_inset);
    if (portrait) out.catalog_width = std::max(0.f, window_width - horizontal_inset);
    out.catalog_columns = catalogColumnsForWidth(out.catalog_width, kCatalogPosterWidth, 6);

    const std::vector<float> rank_widths(4, kRankChipMinWidth);
    out.rank_chip_lines =
        yogaWrapRowLineCount(out.catalog_width, kFilterChipGap, rank_widths);
    const std::vector<float> chip_widths(7, kFilterChipMinWidth);
    out.filter_chip_lines = yogaWrapRowLineCount(out.catalog_width, kFilterChipGap, chip_widths);

    const float filter_rows =
        52.f + (continue_visible ? kCompactButtonHeight : 0.f) +
        static_cast<float>(out.rank_chip_lines) * kCompactButtonHeight +
        static_cast<float>(out.filter_chip_lines) * kCompactButtonHeight + 28.f;
    const float home_rows = filter_rows;
    out.first_row_bottom = 8.f + home_rows + 4.f + 10.f + kCompactButtonHeight + 4.f + 4.f +
                           kCatalogPosterCardHeight;
    out.complete_first_row_visible =
        out.catalog_columns == 6 && out.first_row_bottom <= out.body_height;
    return out;
}

}  // namespace hongguo
