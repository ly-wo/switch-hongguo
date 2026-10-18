#include "hongguo/player_yoga_layout.hpp"
#include "hongguo/player_episode_grid.hpp"

#include <yoga/Yoga.h>

#include <algorithm>
#include <cmath>

namespace hongguo {

namespace {
constexpr float kRootPad = 6.f;
constexpr float kTitleH = 28.f;
constexpr float kSeekH = 44.f;
constexpr float kControlRow1H = 82.f;
constexpr float kControlRow2H = 58.f;
constexpr float kFullscreenStatusH = 32.f;
constexpr float kStatusH = 22.f;
constexpr float kSecondaryMinW = 58.f;
constexpr float kPrimaryMinW = 64.f;
constexpr int kButtonsRow1 = 5;
constexpr int kButtonsRow2 = 4;

void flexFill(YGNodeRef node) {
    if (!node) return;
    YGNodeStyleSetFlexGrow(node, 1.f);
    YGNodeStyleSetFlexShrink(node, 1.f);
    YGNodeStyleSetWidth(node, YGUndefined);
}

void fixedHeight(YGNodeRef node, float height) {
    if (!node) return;
    YGNodeStyleSetFlexGrow(node, 0.f);
    YGNodeStyleSetFlexShrink(node, 0.f);
    YGNodeStyleSetHeight(node, height);
}

void styleChromeButtonNode(YGNodeRef button, bool primary) {
    if (!button) return;
    const float h = primary ? kControlRow1H : kControlRow2H;
    YGNodeStyleSetMinWidth(button, primary ? kPrimaryMinW : kSecondaryMinW);
    YGNodeStyleSetMinHeight(button, h);
    YGNodeStyleSetHeight(button, h);
    YGNodeStyleSetPadding(button, YGEdgeTop, primary ? 4.f : 2.f);
    YGNodeStyleSetPadding(button, YGEdgeBottom, primary ? 2.f : 2.f);
    YGNodeStyleSetPadding(button, YGEdgeLeft, primary ? 4.f : 6.f);
    YGNodeStyleSetPadding(button, YGEdgeRight, primary ? 4.f : 6.f);
    YGNodeStyleSetFlexShrink(button, 1.f);
}
}  // namespace

void applyPlayerEpisodeSideYoga(YGNodeRef tab_body, YGNodeRef pager, YGNodeRef scroll, float min_scroll_h) {
    if (tab_body) {
        YGNodeStyleSetFlexDirection(tab_body, YGFlexDirectionColumn);
        YGNodeStyleSetFlexGrow(tab_body, 1.f);
        YGNodeStyleSetFlexShrink(tab_body, 1.f);
        YGNodeStyleSetMinHeight(tab_body, 0.f);
    }
    if (pager) {
        YGNodeStyleSetFlexGrow(pager, 0.f);
        YGNodeStyleSetFlexShrink(pager, 0.f);
    }
    if (scroll) {
        YGNodeStyleSetFlexGrow(scroll, 1.f);
        YGNodeStyleSetFlexShrink(scroll, 1.f);
        YGNodeStyleSetMinHeight(scroll, std::max(0.f, min_scroll_h));
    }
}

void applyPlayerChromeYoga(const PlayerYogaNodes& n, float content_w, float content_h, bool fullscreen,
                           bool overlay_visible) {
    if (!n.root || !n.left || !n.video || !n.transport || !n.seek_row || !n.row1 || !n.row2 || !n.side) return;
    const auto metrics = playerLayoutForContentSize(content_w, content_h);
    const bool stacked = metrics.stacked && !fullscreen;

    YGNodeStyleSetFlexDirection(n.root, stacked ? YGFlexDirectionColumn : YGFlexDirectionRow);
    YGNodeStyleSetPadding(n.root, YGEdgeAll, fullscreen ? 0.f : kRootPad);

    YGNodeStyleSetFlexDirection(n.left, YGFlexDirectionColumn);
    if (stacked) {
        YGNodeStyleSetFlexGrow(n.left, 0.f);
        YGNodeStyleSetFlexShrink(n.left, 0.f);
    } else {
        flexFill(n.left);
    }

    fixedHeight(n.title, fullscreen ? 0.f : kTitleH);
    if (stacked) {
        fixedHeight(n.video, playerPortraitVideoHeight(metrics));
    } else {
        YGNodeStyleSetHeight(n.video, YGUndefined);
        flexFill(n.video);
    }

    YGNodeStyleSetFlexDirection(n.transport, YGFlexDirectionColumn);
    YGNodeStyleSetPadding(n.transport, YGEdgeAll, fullscreen ? 8.f : 4.f);
    YGNodeStyleSetFlexGrow(n.transport, 0.f);
    YGNodeStyleSetFlexShrink(n.transport, 0.f);
    YGNodeStyleSetPositionType(n.transport, fullscreen ? YGPositionTypeAbsolute : YGPositionTypeRelative);
    YGNodeStyleSetPosition(n.transport, YGEdgeLeft, fullscreen ? 0.f : YGUndefined);
    YGNodeStyleSetPosition(n.transport, YGEdgeRight, fullscreen ? 0.f : YGUndefined);
    YGNodeStyleSetPosition(n.transport, YGEdgeBottom, fullscreen ? 0.f : YGUndefined);
    YGNodeStyleSetWidth(n.transport, YGUndefined);
    YGNodeStyleSetHeight(n.transport, YGUndefined);
    YGNodeStyleSetDisplay(n.transport, fullscreen && !overlay_visible ? YGDisplayNone : YGDisplayFlex);
    fixedHeight(n.seek_row, kSeekH);
    if (n.controls) {
        YGNodeStyleSetFlexDirection(n.controls, YGFlexDirectionColumn);
        YGNodeStyleSetFlexGrow(n.controls, 0.f);
        YGNodeStyleSetFlexShrink(n.controls, 0.f);
    }
    fixedHeight(n.row1, kControlRow1H);
    fixedHeight(n.row2, kControlRow2H);
    if (n.fullscreen_status) {
        fixedHeight(n.fullscreen_status, fullscreen && overlay_visible ? kFullscreenStatusH : 0.f);
    }
    fixedHeight(n.status, fullscreen ? 0.f : kStatusH);
    for (YGNodeRef button : n.buttons) {
        if (!button) continue;
        styleChromeButtonNode(button, n.primary_play && button == n.primary_play);
    }

    if (fullscreen) {
        YGNodeStyleSetDisplay(n.side, YGDisplayNone);
    } else {
        YGNodeStyleSetDisplay(n.side, YGDisplayFlex);
        if (stacked) {
            YGNodeStyleSetWidth(n.side, YGUndefined);
            YGNodeStyleSetMinWidth(n.side, YGUndefined);
            YGNodeStyleSetMaxWidth(n.side, YGUndefined);
            YGNodeStyleSetFlexGrow(n.side, 1.f);
            YGNodeStyleSetFlexShrink(n.side, 1.f);
        } else {
            YGNodeStyleSetWidth(n.side, metrics.side_panel_w);
            YGNodeStyleSetMinWidth(n.side, metrics.side_panel_w);
            YGNodeStyleSetMaxWidth(n.side, metrics.side_panel_w);
            YGNodeStyleSetFlexGrow(n.side, 0.f);
            YGNodeStyleSetFlexShrink(n.side, 0.f);
        }
    }
}

PlayerYogaMeasured measurePlayerChromeYoga(float content_w, float content_h, bool fullscreen) {
    PlayerYogaMeasured out;
    out.content_w = content_w;
    out.content_h = content_h;
    const auto m = playerLayoutForContentSize(content_w, content_h);
    out.stacked = m.stacked && !fullscreen;

    YGNodeRef root = YGNodeNew();
    YGNodeRef left = YGNodeNew();
    YGNodeRef title = YGNodeNew();
    YGNodeInsertChild(left, title, 0);

    YGNodeRef video = YGNodeNew();
    YGNodeInsertChild(left, video, 1);

    YGNodeRef transport = YGNodeNew();
    YGNodeRef seek_row = YGNodeNew();
    YGNodeStyleSetFlexDirection(seek_row, YGFlexDirectionRow);
    YGNodeRef time_l = YGNodeNew();
    fixedHeight(time_l, kSeekH);
    YGNodeStyleSetWidth(time_l, 48.f);
    YGNodeRef slider = YGNodeNew();
    flexFill(slider);
    fixedHeight(slider, kSeekH);
    YGNodeRef time_r = YGNodeNew();
    fixedHeight(time_r, kSeekH);
    YGNodeStyleSetWidth(time_r, 48.f);
    YGNodeInsertChild(seek_row, time_l, 0);
    YGNodeInsertChild(seek_row, slider, 1);
    YGNodeInsertChild(seek_row, time_r, 2);
    YGNodeInsertChild(transport, seek_row, 0);

    YGNodeRef controls = YGNodeNew();
    YGNodeRef row1 = YGNodeNew();
    YGNodeRef row2 = YGNodeNew();
    YGNodeStyleSetFlexDirection(row1, YGFlexDirectionRow);
    YGNodeStyleSetFlexDirection(row2, YGFlexDirectionRow);
    std::vector<YGNodeRef> buttons;
    YGNodeRef primary = nullptr;
    for (int i = 0; i < kButtonsRow1 + kButtonsRow2; ++i) {
        YGNodeRef button = YGNodeNew();
        buttons.push_back(button);
        if (i == 2) primary = button;
        YGNodeInsertChild(i < kButtonsRow1 ? row1 : row2, button,
                          YGNodeGetChildCount(i < kButtonsRow1 ? row1 : row2));
    }
    YGNodeInsertChild(controls, row1, 0);
    YGNodeInsertChild(controls, row2, 1);
    YGNodeInsertChild(transport, controls, 1);

    YGNodeRef fs_status = YGNodeNew();
    YGNodeInsertChild(transport, fs_status, 2);

    YGNodeInsertChild(left, transport, 2);

    YGNodeRef status = YGNodeNew();
    YGNodeInsertChild(left, status, 3);

    YGNodeInsertChild(root, left, 0);

    YGNodeRef side = YGNodeNew();
    YGNodeInsertChild(root, side, 1);

    applyPlayerChromeYoga({root, left, title, video, transport, seek_row, controls, row1, row2, fs_status, status, side,
                           primary, buttons},
                          content_w, content_h, fullscreen);

    YGNodeCalculateLayout(root, content_w, content_h, YGDirectionLTR);

    out.video_w = YGNodeLayoutGetWidth(video);
    out.video_h = YGNodeLayoutGetHeight(video);
    out.transport_h = YGNodeLayoutGetHeight(transport);
    out.seek_row_w = YGNodeLayoutGetWidth(seek_row);
    out.controls_row_w = std::max(YGNodeLayoutGetWidth(row1), YGNodeLayoutGetWidth(row2));
    out.side_panel_w = fullscreen ? 0.f : YGNodeLayoutGetWidth(side);
    out.side_panel_x = fullscreen ? 0.f : YGNodeLayoutGetLeft(side);
    out.row1_h = YGNodeLayoutGetHeight(row1);
    out.row2_h = YGNodeLayoutGetHeight(row2);
    out.root_right = YGNodeLayoutGetLeft(root) + YGNodeLayoutGetWidth(root);
    out.root_bottom = YGNodeLayoutGetTop(root) + YGNodeLayoutGetHeight(root);
    out.buttons_laid_out = kButtonsRow1 + kButtonsRow2;

    YGNodeFreeRecursive(root);
    return out;
}

PlayerEpisodeSideMeasured measurePlayerEpisodeSideYoga(float content_w, float content_h, int episode_rows,
                                                       int episode_cols) {
    PlayerEpisodeSideMeasured out;
    constexpr float kTabH = 40.f;
    constexpr float kPagerH = 34.f;
    const float side_w = playerLayoutForContentSize(content_w, content_h).side_panel_w;
    const float inner_w = std::max(120.f, side_w - 16.f);
    const float cell_w = episodeCellWidth(inner_w);
    const int cells = std::max(1, episode_rows * std::max(1, episode_cols));

    YGNodeRef root = YGNodeNew();
    YGNodeStyleSetFlexDirection(root, YGFlexDirectionColumn);
    YGNodeStyleSetWidth(root, side_w);
    YGNodeStyleSetHeight(root, content_h);

    YGNodeRef tabs = YGNodeNew();
    fixedHeight(tabs, kTabH);
    YGNodeInsertChild(root, tabs, 0);

    YGNodeRef tab_body = YGNodeNew();
    YGNodeInsertChild(root, tab_body, 1);
    flexFill(tab_body);

    YGNodeRef pager = YGNodeNew();
    fixedHeight(pager, kPagerH);
    YGNodeRef scroll = YGNodeNew();
    YGNodeRef panel = YGNodeNew();
    YGNodeRef wrap = YGNodeNew();
    YGNodeStyleSetFlexDirection(wrap, YGFlexDirectionRow);
    YGNodeStyleSetFlexWrap(wrap, YGWrapWrap);
    YGNodeStyleSetWidth(wrap, inner_w);
    for (int i = 0; i < cells; ++i) {
        YGNodeRef cell = YGNodeNew();
        YGNodeStyleSetWidth(cell, cell_w);
        YGNodeStyleSetHeight(cell, kPlayerEpisodeCellH);
        YGNodeStyleSetMargin(cell, YGEdgeRight, kPlayerEpisodeCellGap);
        YGNodeStyleSetMargin(cell, YGEdgeBottom, kPlayerEpisodeCellGap);
        YGNodeInsertChild(wrap, cell, YGNodeGetChildCount(wrap));
    }
    YGNodeInsertChild(panel, wrap, 0);
    YGNodeStyleSetMinHeight(panel, episodeGridContentMinHeight(std::max(1, episode_rows)));
    YGNodeInsertChild(scroll, panel, 0);
    YGNodeInsertChild(tab_body, pager, 0);
    YGNodeInsertChild(tab_body, scroll, 1);
    applyPlayerEpisodeSideYoga(tab_body, pager, scroll, 0.f);

    YGNodeCalculateLayout(root, side_w, content_h, YGDirectionLTR);

    out.side_h = YGNodeLayoutGetHeight(root);
    out.tab_h = YGNodeLayoutGetHeight(tabs);
    out.pager_h = YGNodeLayoutGetHeight(pager);
    out.scroll_h = YGNodeLayoutGetHeight(scroll);
    out.panel_h = YGNodeLayoutGetHeight(panel);
    out.scroll_bottom = YGNodeLayoutGetTop(scroll) + out.scroll_h;
    YGNodeFreeRecursive(root);
    return out;
}

}  // namespace hongguo
