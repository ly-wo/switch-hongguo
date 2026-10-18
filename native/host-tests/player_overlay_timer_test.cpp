#include "hongguo/player_overlay_policy.hpp"
#include "hongguo/player_overlay_timer.hpp"
#include "hongguo/test_assert.hpp"

#include <iostream>

int main() {
    using hongguo::PlayerOverlayHideTimer;

    PlayerOverlayHideTimer timer;
    const int64_t t0 = 1'000'000;
    timer.onUserInteraction(t0);
    HONGGUO_TEST_ASSERT(timer.hide_deadline_ms == t0 + hongguo::kPlayerOverlayAutoHideMs);

    for (int i = 0; i < 240; ++i) timer.onPlaybackTick(t0 + i * 16);
    HONGGUO_TEST_ASSERT(timer.shouldFireHide(t0 + hongguo::kPlayerOverlayAutoHideMs, timer.armed_generation));

    timer.onUserInteraction(t0 + 500);
    const uint64_t gen = timer.armed_generation;
    HONGGUO_TEST_ASSERT(!timer.shouldFireHide(t0 + 2000, gen));
    HONGGUO_TEST_ASSERT(timer.shouldFireHide(t0 + 500 + hongguo::kPlayerOverlayAutoHideMs, gen));

    HONGGUO_TEST_ASSERT(timer.tryArmDelay(t0, true, true, true, false, false, false, false, true));
    HONGGUO_TEST_ASSERT(timer.delay_pending);
    HONGGUO_TEST_ASSERT(!timer.tryArmDelay(t0 + 1, true, true, true, false, false, false, false, true));

    const uint64_t armed = timer.armed_generation;
    timer.onCancelDelay();
    HONGGUO_TEST_ASSERT(timer.staleCallback(armed));

    HONGGUO_TEST_ASSERT(!hongguo::playerOverlayAllowsAutoHide(true, true, true, false, false, false, true, true));
    HONGGUO_TEST_ASSERT(!hongguo::playerOverlayAllowsAutoHide(true, true, true, false, false, false, false, false));
    HONGGUO_TEST_ASSERT(hongguo::playerOverlayAllowsAutoHide(true, true, true, false, false, false, false, true));

    timer.onResumePlaying(t0 + 9000);
    HONGGUO_TEST_ASSERT(timer.shouldFireHide(t0 + 9000 + hongguo::kPlayerOverlayAutoHideMs, timer.armed_generation));

    std::cout << "player_overlay_timer_test: ok\n";
    return 0;
}
