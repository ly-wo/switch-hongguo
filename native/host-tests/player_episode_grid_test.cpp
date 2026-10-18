#include "hongguo/player_episode_grid.hpp"
#include "hongguo/test_assert.hpp"

#include <cstdio>
#include <vector>

int main() {
    HONGGUO_TEST_ASSERT(hongguo::episodePageCount(0) == 1);
    HONGGUO_TEST_ASSERT(hongguo::episodePageCount(1) == 1);
    HONGGUO_TEST_ASSERT(hongguo::episodePageCount(48) == 1);
    HONGGUO_TEST_ASSERT(hongguo::episodePageCount(49) == 2);
    HONGGUO_TEST_ASSERT(hongguo::episodePageCount(200) == 5);
    HONGGUO_TEST_ASSERT(hongguo::episodePageCount(201) == 5);

    HONGGUO_TEST_ASSERT(hongguo::episodePageForIndex(1) == 0);
    HONGGUO_TEST_ASSERT(hongguo::episodePageForIndex(48) == 0);
    HONGGUO_TEST_ASSERT(hongguo::episodePageForIndex(49) == 1);
    HONGGUO_TEST_ASSERT(hongguo::episodePageForIndex(200) == 4);

    HONGGUO_TEST_ASSERT(hongguo::episodeRangeStart(4) == 192);
    HONGGUO_TEST_ASSERT(hongguo::episodeRangeEnd(4, 200) == 200);
    HONGGUO_TEST_ASSERT(hongguo::episodeRangeEnd(4, 220) == 220);

    const float cell = hongguo::episodeCellWidth(340.f);
    HONGGUO_TEST_ASSERT(cell >= hongguo::kPlayerEpisodeCellMinW);
    HONGGUO_TEST_ASSERT(hongguo::episodeColumnsForPanel(340.f, cell) >= 3);

    struct Ep {
        int vid_index;
    };
    const std::vector<Ep> sparse = {{5}, {12}, {49}, {200}};
    HONGGUO_TEST_ASSERT(hongguo::episodeListPositionForVidIndex(sparse, 12) == 1);
    HONGGUO_TEST_ASSERT(hongguo::episodePageForListPosition(1) == 0);
    HONGGUO_TEST_ASSERT(hongguo::episodePageForListPosition(2) == 0);
    HONGGUO_TEST_ASSERT(hongguo::episodePageForListPosition(3) == 0);
    HONGGUO_TEST_ASSERT(hongguo::episodePageForListPosition(48) == 1);
    HONGGUO_TEST_ASSERT(hongguo::episodePageForListPosition(199) == 4);

    const int rows = 6;
    HONGGUO_TEST_ASSERT(hongguo::episodeGridContentMinHeight(rows) >= 6 * hongguo::kPlayerEpisodeCellH);
    HONGGUO_TEST_ASSERT(hongguo::episodeCellOffsetInPanel(220.f, 100.f) == 112.f);
    HONGGUO_TEST_ASSERT(hongguo::episodeListPositionForVidIndex(std::vector<Ep>{}, 5) == -1);

    struct Ep3 {
        int vid_index;
    };
    HONGGUO_TEST_ASSERT(hongguo::episodePageForListPosition(
                            hongguo::episodeListPositionForVidIndex(std::vector<Ep3>{{12}}, 12)) == 0);

    std::printf("player_episode_grid_test: ok cell=%.1f\n", cell);
    return 0;
}
