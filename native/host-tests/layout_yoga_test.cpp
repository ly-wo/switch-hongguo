#include <yoga/Yoga.h>
#include "hongguo/main_ui_layout.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {

constexpr float kWindowW = 1280.f;
constexpr float kWindowH = 720.f;
constexpr float kSidebarW = hongguo::kMainSidebarWidth;

void applyFlexContent(YGNodeRef content) {
    YGNodeStyleSetFlexGrow(content, 1.f);
    YGNodeStyleSetFlexShrink(content, 1.f);
    YGNodeStyleSetWidth(content, YGUndefined);
    YGNodeStyleSetMinWidth(content, YGUndefined);
}

void applyPercentMinWidthTrap(YGNodeRef content) {
    YGNodeStyleSetFlexGrow(content, 1.f);
    YGNodeStyleSetFlexShrink(content, 1.f);
    YGNodeStyleSetWidthPercent(content, 100.f);
    YGNodeStyleSetMinWidthPercent(content, 100.f);
}

float layoutTabContentWidth(float window_w, float window_h, bool use_trap) {
    YGNodeRef root = YGNodeNew();
    YGNodeRef sidebar = YGNodeNew();
    YGNodeInsertChild(root, sidebar, 0);

    YGNodeRef content = YGNodeNew();
    if (use_trap)
        applyPercentMinWidthTrap(content);
    else
        applyFlexContent(content);

    YGNodeRef scroll = YGNodeNew();
    YGNodeStyleSetFlexGrow(scroll, 1.f);
    YGNodeStyleSetWidth(scroll, YGUndefined);
    YGNodeStyleSetMinWidth(scroll, YGUndefined);
    YGNodeInsertChild(content, scroll, 0);
    YGNodeInsertChild(root, content, 1);
    hongguo::applyMainShellYoga({root, sidebar, content}, window_w, window_h);
    if (use_trap) applyPercentMinWidthTrap(content);

    YGNodeCalculateLayout(root, window_w, window_h, YGDirectionLTR);
    const float w = YGNodeLayoutGetWidth(content);
    YGNodeFreeRecursive(root);
    return w;
}

float layoutNavWidth(float window_w, float window_h) {
    YGNodeRef root = YGNodeNew();
    YGNodeRef nav = YGNodeNew();
    YGNodeRef content = YGNodeNew();
    YGNodeInsertChild(root, nav, 0);
    YGNodeInsertChild(root, content, 1);
    hongguo::applyMainShellYoga({root, nav, content}, window_w, window_h);
    YGNodeCalculateLayout(root, window_w, window_h, YGDirectionLTR);
    const float w = YGNodeLayoutGetWidth(nav);
    YGNodeFreeRecursive(root);
    return w;
}

}  // namespace

int main() {
    const float expected_land = kWindowW - kSidebarW;
    if (kSidebarW < 160.f || kSidebarW > 180.f) return 1;
    const float good = layoutTabContentWidth(kWindowW, kWindowH, false);
    const float bad = layoutTabContentWidth(kWindowW, kWindowH, true);
    if (good > expected_land + 2.f || good < expected_land - 8.f) {
        std::fprintf(stderr, "landscape flex content width %.1f expected ~%.1f\n", good, expected_land);
        return 1;
    }
    if (bad < expected_land + 50.f) {
        std::fprintf(stderr, "percent min-width trap should overflow (got %.1f)\n", bad);
        return 1;
    }
    const float good_port = layoutTabContentWidth(720.f, 1280.f, false);
    if (good_port < 700.f || good_port > 724.f) {
        std::fprintf(stderr, "portrait stacked shell content width %.1f expected ~720\n", good_port);
        return 1;
    }
    const float nav_land = layoutNavWidth(kWindowW, kWindowH);
    const float nav_port = layoutNavWidth(720.f, 1280.f);
    if (nav_land < kSidebarW - 2.f || nav_land > kSidebarW + 2.f) {
        std::fprintf(stderr, "landscape nav width %.1f expected %.1f\n", nav_land, kSidebarW);
        return 1;
    }
    if (nav_port < 700.f || nav_port > 724.f) {
        std::fprintf(stderr, "portrait nav width %.1f expected ~720\n", nav_port);
        return 1;
    }
    if (hongguo::catalogColumnsForWidth(good, hongguo::kCatalogPosterWidth, 6) != 6) return 1;
    const int portrait_cols = hongguo::catalogColumnsForWidth(good_port, hongguo::kCatalogPosterWidth, 6);
    if (portrait_cols >= 6 || portrait_cols < 2) return 1;

    const auto home = hongguo::mainHomeLayoutForWindow(1280.f, 720.f, false, true);
    if (home.body_height != 647.f) return 1;
    if (home.catalog_columns != 6 || !home.complete_first_row_visible) return 1;
    if (home.first_row_bottom > home.body_height) return 1;
    if (home.filter_chip_lines != 1 || home.rank_chip_lines != 1) {
        std::fprintf(stderr, "landscape filters should stay compact (chip lines=%d rank lines=%d)\n",
                     home.filter_chip_lines, home.rank_chip_lines);
        return 1;
    }

    const auto home_port = hongguo::mainHomeLayoutForWindow(720.f, 1280.f, false, true);
    if (home_port.catalog_width < 640.f) {
        std::fprintf(stderr, "portrait catalog width %.1f too narrow\n", home_port.catalog_width);
        return 1;
    }
    if (home_port.catalog_columns < 4) return 1;
    if (home_port.filter_chip_lines < 2) {
        std::fprintf(stderr, "portrait genre chips should wrap (lines=%d)\n", home_port.filter_chip_lines);
        return 1;
    }

    std::vector<float> six_posters(6, hongguo::kCatalogPosterWidth);
    const int land_poster_lines =
        hongguo::yogaWrapRowLineCount(home.catalog_width, hongguo::kFilterChipGap, six_posters);
    const int port_poster_lines =
        hongguo::yogaWrapRowLineCount(home_port.catalog_width, hongguo::kFilterChipGap, six_posters);
    if (land_poster_lines != 1) {
        std::fprintf(stderr, "landscape catalog wrap should fit one row (lines=%d)\n", land_poster_lines);
        return 1;
    }
    if (port_poster_lines < 2) {
        std::fprintf(stderr, "portrait catalog wrap should use multiple rows (lines=%d)\n", port_poster_lines);
        return 1;
    }

    const float land2 = layoutTabContentWidth(kWindowW, kWindowH, false);
    const float port2 = layoutTabContentWidth(720.f, 1280.f, false);
    const float land3 = layoutTabContentWidth(kWindowW, kWindowH, false);
    if (std::abs(land2 - land3) > 1.f || std::abs(land2 - good) > 1.f) return 1;
    if (std::abs(port2 - good_port) > 1.f) return 1;

    if (hongguo::kCatalogPosterContentWidth + 2.f * hongguo::kCatalogPosterPadding >
        hongguo::kCatalogPosterWidth)
        return 1;
    if (hongguo::kCompactButtonHeight - 2.f * hongguo::kCompactButtonPaddingY <
        hongguo::kCompactButtonTextHeight)
        return 1;
    std::printf("ok layout yoga tab content land=%.1f portrait=%.1f posters L%d/P%d\n", good, good_port,
                land_poster_lines, port_poster_lines);
    return 0;
}
