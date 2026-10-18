#include "hongguo/player_overlay_runtime.hpp"
#include "hongguo/test_assert.hpp"

#include <iostream>

int main() {
    using hongguo::PlayerOverlayRuntime;

    PlayerOverlayRuntime rt;
    const int64_t t0 = 1'000'000;

    auto tick = [&](int64_t t, bool playing, bool paused) {
        return rt.observeAutoHideEligibility(t, true, true, playing, paused, false, false);
    };

    auto e0 = tick(t0, true, false);
    HONGGUO_TEST_ASSERT(e0.became_eligible && e0.should_arm_delay);
    HONGGUO_TEST_ASSERT(rt.timer.hide_deadline_ms == t0 + hongguo::kPlayerOverlayAutoHideMs);

    auto e_stable = tick(t0 + 2000, true, false);
    HONGGUO_TEST_ASSERT(e_stable.eligible_now);
    HONGGUO_TEST_ASSERT(!e_stable.should_arm_delay);
    HONGGUO_TEST_ASSERT(rt.timer.hide_deadline_ms == t0 + hongguo::kPlayerOverlayAutoHideMs);

    auto e_pause = tick(t0 + 3000, true, true);
    HONGGUO_TEST_ASSERT(e_pause.became_ineligible);
    HONGGUO_TEST_ASSERT(rt.timer.hide_deadline_ms == 0);

    for (int64_t t = t0 + 4000; t < t0 + 13'000; t += 500)
        HONGGUO_TEST_ASSERT(!tick(t, true, true).eligible_now);

    const int64_t t_resume_ack = t0 + 13'000;
    auto e_resume = tick(t_resume_ack, true, false);
    HONGGUO_TEST_ASSERT(e_resume.became_eligible && e_resume.should_arm_delay);
    HONGGUO_TEST_ASSERT(rt.timer.hide_deadline_ms == t_resume_ack + hongguo::kPlayerOverlayAutoHideMs);
    HONGGUO_TEST_ASSERT(!rt.timer.shouldFireHide(t_resume_ack + 3999, rt.timer.armed_generation));
    HONGGUO_TEST_ASSERT(rt.timer.shouldFireHide(t_resume_ack + 4000, rt.timer.armed_generation));

    rt.resetEligibilityObservation();
    const int64_t t_cmd = 2'000'000;
    tick(t_cmd, true, true);
    HONGGUO_TEST_ASSERT(!tick(t_cmd + 1, true, true).should_arm_delay);
    auto late = tick(t_cmd + 50, true, false);
    HONGGUO_TEST_ASSERT(late.became_eligible);
    HONGGUO_TEST_ASSERT(rt.timer.hide_deadline_ms == (t_cmd + 50) + hongguo::kPlayerOverlayAutoHideMs);

    rt.onSeekInteractionBegin();
    HONGGUO_TEST_ASSERT(!rt.allowsAutoHide(true, true, true, false, false, false));
    rt.onSeekInteractionEnd();
    auto after_seek = tick(t_cmd + 60, true, false);
    HONGGUO_TEST_ASSERT(!after_seek.became_ineligible);

    rt.menu_hold = true;
    HONGGUO_TEST_ASSERT(!rt.allowsAutoHide(true, true, true, false, false, false));
    rt.menu_hold = false;
    rt.activity_foreground = false;
    HONGGUO_TEST_ASSERT(!rt.allowsAutoHide(true, true, true, false, false, false));

    std::cout << "player_overlay_runtime_test: ok\n";
    return 0;
}
