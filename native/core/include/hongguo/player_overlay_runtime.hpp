#pragma once

#include "hongguo/player_overlay_timer.hpp"

#include <cstdint>
#include <optional>

namespace hongguo {

struct OverlayEligibilityTick {
    bool eligible_now{false};
    bool became_eligible{false};
    bool became_ineligible{false};
    /** Arm a new delay callback (fresh deadline after false->true or first eligible). */
    bool should_arm_delay{false};
};

/** Production overlay hold/eligibility state (host-testable, no UI). */
struct PlayerOverlayRuntime {
    PlayerOverlayHideTimer timer;
    bool menu_hold{false};
    bool activity_foreground{true};
    bool seek_hold{false};

    bool allowsAutoHide(bool fullscreen, bool overlay_visible, bool playing, bool paused, bool slider_dragging,
                        bool playback_error) const {
        return playerOverlayAllowsAutoHide(fullscreen, overlay_visible, playing, paused,
                                          seek_hold || slider_dragging, playback_error, menu_hold, activity_foreground);
    }

    /**
     * Observe actual playback eligibility on each tick. Stable eligible ticks do not extend the deadline.
     * false->true sets now+4s; true->false invalidates pending hide state.
     */
    OverlayEligibilityTick observeAutoHideEligibility(int64_t now_ms, bool fullscreen, bool overlay_visible,
                                                      bool playing, bool paused, bool slider_dragging,
                                                      bool playback_error) {
        const bool eligible =
            allowsAutoHide(fullscreen, overlay_visible, playing, paused, slider_dragging, playback_error);
        OverlayEligibilityTick out;
        out.eligible_now = eligible;
        if (!last_eligible_.has_value()) {
            last_eligible_ = eligible;
            if (eligible) {
                timer.onUserInteraction(now_ms);
                out.became_eligible = true;
                out.should_arm_delay = true;
            }
            return out;
        }
        const bool was = *last_eligible_;
        last_eligible_ = eligible;
        if (was && !eligible) {
            out.became_ineligible = true;
            timer.onCancelDelay();
            return out;
        }
        if (!was && eligible) {
            out.became_eligible = true;
            timer.onUserInteraction(now_ms);
            out.should_arm_delay = true;
        }
        return out;
    }

    void onSeekInteractionBegin() {
        seek_hold = true;
        timer.onCancelDelay();
    }

    void onSeekInteractionEnd() { seek_hold = false; }

    void resetEligibilityObservation() { last_eligible_.reset(); }

private:
    std::optional<bool> last_eligible_;
};

}  // namespace hongguo
