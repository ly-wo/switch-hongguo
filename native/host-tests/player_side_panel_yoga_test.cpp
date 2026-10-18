#include "hongguo/player_episode_grid.hpp"
#include "hongguo/player_yoga_layout.hpp"
#include "hongguo/test_assert.hpp"

#include <iostream>

int main() {
    const auto land = hongguo::measurePlayerEpisodeSideYoga(1280.f, 559.f, 6, 5);
    HONGGUO_TEST_ASSERT(land.scroll_h > 120.f);
    HONGGUO_TEST_ASSERT(land.pager_h >= 30.f && land.pager_h <= 40.f);
    HONGGUO_TEST_ASSERT(land.panel_h >= hongguo::episodeGridContentMinHeight(6));
    HONGGUO_TEST_ASSERT(land.scroll_bottom <= 559.f + 1.f);

    const auto port = hongguo::measurePlayerEpisodeSideYoga(720.f, 1119.f, 8, 5);
    HONGGUO_TEST_ASSERT(port.scroll_h > 200.f);
    HONGGUO_TEST_ASSERT(port.panel_h >= hongguo::episodeGridContentMinHeight(8));
    HONGGUO_TEST_ASSERT(port.scroll_bottom <= 1119.f + 1.f);

    const float off = hongguo::episodeScrollOffsetClamped(400.f, 520.f, 180.f);
    HONGGUO_TEST_ASSERT(off == 340.f);

    std::cout << "player_side_panel_yoga_test: ok land_scroll=" << land.scroll_h << " port_scroll=" << port.scroll_h
              << "\n";
    return 0;
}
