#pragma once

#include "hongguo/player_layout.hpp"
#include <yoga/Yoga.h>
#include <vector>

namespace hongguo {

/** Measured bounds from the shared Yoga tree used by host tests (mirrors player chrome policy). */
struct PlayerYogaMeasured {
    float content_w{0.f};
    float content_h{0.f};
    float video_w{0.f};
    float video_h{0.f};
    float transport_h{0.f};
    float seek_row_w{0.f};
    float controls_row_w{0.f};
    float side_panel_w{0.f};
    float side_panel_x{0.f};
    float row1_h{0.f};
    float row2_h{0.f};
    float root_right{0.f};
    float root_bottom{0.f};
    int buttons_laid_out{0};
    bool stacked{false};
};

struct PlayerYogaNodes {
    YGNodeRef root{nullptr};
    YGNodeRef left{nullptr};
    YGNodeRef title{nullptr};
    YGNodeRef video{nullptr};
    YGNodeRef transport{nullptr};
    YGNodeRef seek_row{nullptr};
    YGNodeRef controls{nullptr};
    YGNodeRef row1{nullptr};
    YGNodeRef row2{nullptr};
    YGNodeRef fullscreen_status{nullptr};
    YGNodeRef status{nullptr};
    YGNodeRef side{nullptr};
    YGNodeRef primary_play{nullptr};
    std::vector<YGNodeRef> buttons;
};

/** The single player-chrome policy used on production Borealis YGNodes and in host measurement. */
void applyPlayerChromeYoga(const PlayerYogaNodes& nodes, float content_w, float content_h, bool fullscreen,
                           bool overlay_visible = true);

/** Episode tab: pager stays fixed; scroll area flex-fills remaining height (min height 0). */
void applyPlayerEpisodeSideYoga(YGNodeRef tab_body, YGNodeRef pager, YGNodeRef scroll, float min_scroll_h = 0.f);

struct PlayerEpisodeSideMeasured {
    float side_h{0.f};
    float tab_h{0.f};
    float pager_h{0.f};
    float scroll_h{0.f};
    float panel_h{0.f};
    float scroll_bottom{0.f};
};

/** Host fixture: tabs + pager + scroll + wrapped episode grid inside 370px side column. */
PlayerEpisodeSideMeasured measurePlayerEpisodeSideYoga(float content_w, float content_h, int episode_rows,
                                                       int episode_cols);

/** Layout player root with left column + optional 370px side panel; fullscreen hides side panel. */
PlayerYogaMeasured measurePlayerChromeYoga(float content_w, float content_h, bool fullscreen);

}  // namespace hongguo
