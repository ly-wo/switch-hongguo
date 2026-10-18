#pragma once

#include "hongguo/player_overlay_policy.hpp"

#include <cstdint>

namespace hongguo {

/** Host-testable overlay hide scheduling (no Borealis delay). */
struct PlayerOverlayHideTimer {
    uint64_t generation{0};
    uint64_t armed_generation{0};
    int64_t hide_deadline_ms{0};
    bool delay_pending{false};

    void invalidateArmed() {
        ++generation;
        armed_generation = generation;
        delay_pending = false;
        hide_deadline_ms = 0;
    }

    void onUserInteraction(int64_t now_ms) {
        ++generation;
        delay_pending = false;
        armed_generation = generation;
        hide_deadline_ms = now_ms + kPlayerOverlayAutoHideMs;
    }

    void onCancelDelay() { invalidateArmed(); }

    void onResumePlaying(int64_t now_ms) { onUserInteraction(now_ms); }

    bool tryArmDelay(int64_t now_ms, bool fullscreen, bool overlay_visible, bool playing, bool paused, bool seeking,
                     bool playback_error, bool menu_hold, bool activity_foreground) {
        if (!playerOverlayAllowsAutoHide(fullscreen, overlay_visible, playing, paused, seeking, playback_error,
                                         menu_hold, activity_foreground))
            return false;
        if (hide_deadline_ms <= 0) hide_deadline_ms = now_ms + kPlayerOverlayAutoHideMs;
        if (delay_pending) return false;
        delay_pending = true;
        armed_generation = generation;
        return true;
    }

    void onPlaybackTick(int64_t now_ms) { (void)now_ms; }

    bool shouldFireHide(int64_t now_ms, uint64_t callback_generation) const {
        if (callback_generation != armed_generation) return false;
        if (hide_deadline_ms <= 0) return false;
        return now_ms >= hide_deadline_ms;
    }

    void onHideFired() {
        delay_pending = false;
        hide_deadline_ms = 0;
    }

    bool staleCallback(uint64_t callback_generation) const { return callback_generation != generation; }
};

}  // namespace hongguo
