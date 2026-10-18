#pragma once

#include <borealis/core/view.hpp>

#include <algorithm>
#include <cmath>

/** Flex child in a row (e.g. TabFrame content): fill remaining space without 100% min-width. */
inline void layoutFlexFillRemaining(brls::View* v) {
    v->setGrow(1.f);
    v->setShrink(1.f);
    v->setWidth(brls::View::AUTO);
    v->setMinWidth(brls::View::AUTO);
}

/** Activity / TabFrame root: grow to fill parent without width-percent min-width trap. */
inline void layoutFillWindow(brls::View* v) {
    layoutFlexFillRemaining(v);
    v->setHeightPercentage(100.f);
}

inline void layoutIntrinsicHeight(brls::View* v) {
    v->setGrow(0.f);
    v->setShrink(0.f);
}

/** Toolbar label: take leftover row space and ellipsize instead of forcing row width. */
inline void layoutToolbarLabel(brls::View* v) {
    v->setGrow(1.f);
    v->setShrink(1.f);
    v->setWidth(brls::View::AUTO);
    v->setMinWidth(brls::View::AUTO);
}

/** ScrollingFrame in a column: grow vertically, flex width in parent. */
inline void layoutFlexScrollArea(brls::View* v) {
    layoutFlexFillRemaining(v);
}

/** Scroll inner content: match parent width without Borealis 100% min-width coupling. */
inline void layoutScrollContent(brls::View* v) {
    v->setGrow(0.f);
    v->setShrink(0.f);
    v->setWidthPercentage(100.f);
    v->setMinWidth(brls::View::AUTO);
}

inline int catalogGridColumnsForWidth(float content_width, float poster_w, int max_cols = 4) {
    if (content_width < 1.f) content_width = 1080.f;
    const float cell = poster_w + 20.f;
    int cols = static_cast<int>(std::floor(content_width / cell));
    cols = std::max(1, cols);
    return std::min(cols, max_cols);
}

inline int episodeGridColumnsForWidth(float content_width, float cell_w, int max_cols = 8) {
    if (content_width < 1.f) content_width = 800.f;
    const float cell = cell_w + 8.f;
    int cols = static_cast<int>(std::floor(content_width / cell));
    cols = std::max(2, cols);
    return std::min(cols, max_cols);
}
