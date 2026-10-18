#include "hongguo/player_layout.hpp"
#include "hongguo/player_yoga_layout.hpp"
#include "hongguo/test_assert.hpp"

#include <cmath>
#include <iostream>
#include <vector>

namespace {
struct TransitionTree {
    YGNodeRef root{YGNodeNew()};
    YGNodeRef left{YGNodeNew()};
    YGNodeRef title{YGNodeNew()};
    YGNodeRef video{YGNodeNew()};
    YGNodeRef transport{YGNodeNew()};
    YGNodeRef seek{YGNodeNew()};
    YGNodeRef controls{YGNodeNew()};
    YGNodeRef row1{YGNodeNew()};
    YGNodeRef row2{YGNodeNew()};
    YGNodeRef fullscreen_status{YGNodeNew()};
    YGNodeRef status{YGNodeNew()};
    YGNodeRef side{YGNodeNew()};
    YGNodeRef primary_play{nullptr};
    std::vector<YGNodeRef> buttons;

    TransitionTree() {
        YGNodeInsertChild(left, title, 0);
        YGNodeInsertChild(left, video, 1);
        YGNodeInsertChild(transport, seek, 0);
        YGNodeInsertChild(controls, row1, 0);
        YGNodeInsertChild(controls, row2, 1);
        YGNodeInsertChild(transport, controls, 1);
        YGNodeInsertChild(transport, fullscreen_status, 2);
        YGNodeInsertChild(left, transport, 2);
        YGNodeInsertChild(left, status, 3);
        YGNodeInsertChild(root, left, 0);
        YGNodeInsertChild(root, side, 1);
        for (int i = 0; i < 9; ++i) {
            auto* button = YGNodeNew();
            buttons.push_back(button);
            if (i == 2) primary_play = button;
            YGNodeInsertChild(i < 5 ? row1 : row2, button,
                              YGNodeGetChildCount(i < 5 ? row1 : row2));
        }
    }
    ~TransitionTree() { YGNodeFreeRecursive(root); }
    hongguo::PlayerYogaNodes nodes() {
        return {root, left, title, video, transport, seek, controls, row1, row2, fullscreen_status, status, side,
                primary_play, buttons};
    }
};
}  // namespace

int main() {
    auto land = hongguo::playerLayoutForContentSize(1280.f, 720.f);
    HONGGUO_TEST_ASSERT(!land.stacked);
    HONGGUO_TEST_ASSERT(hongguo::playerLayoutValidLandscape(land));

    const auto y_land = hongguo::measurePlayerChromeYoga(1280.f, 720.f, false);
    HONGGUO_TEST_ASSERT(y_land.video_w > 800.f);
    HONGGUO_TEST_ASSERT(y_land.video_h > 200.f);
    HONGGUO_TEST_ASSERT(y_land.transport_h > 70.f);
    HONGGUO_TEST_ASSERT(y_land.seek_row_w > 400.f);
    HONGGUO_TEST_ASSERT(y_land.side_panel_w >= 340.f && y_land.side_panel_w <= 390.f);
    HONGGUO_TEST_ASSERT(y_land.side_panel_x + y_land.side_panel_w <= 1280.f);
    HONGGUO_TEST_ASSERT(y_land.row1_h >= 40.f && y_land.row2_h >= 40.f);
    HONGGUO_TEST_ASSERT(y_land.root_right <= 1280.f && y_land.root_bottom <= 720.f);
    HONGGUO_TEST_ASSERT(y_land.buttons_laid_out == 9);
    HONGGUO_TEST_ASSERT(y_land.row1_h >= 78.f);
    const auto y_hidden = hongguo::measurePlayerChromeYoga(1280.f, 720.f, true);
    HONGGUO_TEST_ASSERT(y_hidden.video_h >= 719.f);

    const auto y_full = hongguo::measurePlayerChromeYoga(1280.f, 720.f, true);
    HONGGUO_TEST_ASSERT(y_full.side_panel_w < 1.f);
    HONGGUO_TEST_ASSERT(y_full.video_w > y_land.video_w * 0.9f);
    HONGGUO_TEST_ASSERT(y_full.root_right <= 1280.f && y_full.root_bottom <= 720.f);

    const auto y_port = hongguo::measurePlayerChromeYoga(720.f, 1280.f, false);
    HONGGUO_TEST_ASSERT(y_port.stacked);
    HONGGUO_TEST_ASSERT(y_port.video_h > 200.f);
    HONGGUO_TEST_ASSERT(y_port.transport_h > 0.f);
    HONGGUO_TEST_ASSERT(y_port.root_right <= 720.f && y_port.root_bottom <= 1280.f);

    const auto y_return = hongguo::measurePlayerChromeYoga(1280.f, 720.f, false);
    HONGGUO_TEST_ASSERT(std::abs(y_return.side_panel_w - y_land.side_panel_w) < 0.1f);
    HONGGUO_TEST_ASSERT(std::abs(y_return.video_w - y_land.video_w) < 0.1f);

    TransitionTree same_tree;
    hongguo::applyPlayerChromeYoga(same_tree.nodes(), 1280.f, 559.f, false);
    YGNodeCalculateLayout(same_tree.root, 1280.f, 559.f, YGDirectionLTR);
    const float normal_video_w = YGNodeLayoutGetWidth(same_tree.video);
    hongguo::applyPlayerChromeYoga(same_tree.nodes(), 1280.f, 720.f, true);
    YGNodeCalculateLayout(same_tree.root, 1280.f, 720.f, YGDirectionLTR);
    HONGGUO_TEST_ASSERT(YGNodeLayoutGetWidth(same_tree.video) >= 1279.f);
    HONGGUO_TEST_ASSERT(YGNodeLayoutGetHeight(same_tree.video) >= 719.f);
    HONGGUO_TEST_ASSERT(YGNodeLayoutGetTop(same_tree.transport) >= 480.f);
    hongguo::applyPlayerChromeYoga(same_tree.nodes(), 1280.f, 720.f, true, false);
    YGNodeCalculateLayout(same_tree.root, 1280.f, 720.f, YGDirectionLTR);
    HONGGUO_TEST_ASSERT(YGNodeStyleGetDisplay(same_tree.transport) == YGDisplayNone);
    HONGGUO_TEST_ASSERT(YGNodeLayoutGetHeight(same_tree.video) >= 719.f);
    hongguo::applyPlayerChromeYoga(same_tree.nodes(), 1280.f, 559.f, false);
    YGNodeCalculateLayout(same_tree.root, 1280.f, 559.f, YGDirectionLTR);
    HONGGUO_TEST_ASSERT(std::abs(YGNodeLayoutGetWidth(same_tree.video) - normal_video_w) < 0.1f);
    HONGGUO_TEST_ASSERT(YGNodeLayoutGetTop(same_tree.transport) < 500.f);

    std::cout << "player_layout_yoga_test: ok land_video=" << y_land.video_w << "x" << y_land.video_h
              << " transport_h=" << y_land.transport_h << "\n";
    return 0;
}
