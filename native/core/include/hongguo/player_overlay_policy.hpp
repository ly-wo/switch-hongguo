#pragma once

namespace hongguo {

inline constexpr int kPlayerOverlayAutoHideMs = 4000;

inline bool playerOverlayAllowsAutoHide(bool fullscreen, bool overlay_visible, bool playing, bool paused,
                                        bool seeking, bool playback_error, bool menu_hold, bool activity_foreground) {
    if (!fullscreen || !overlay_visible) return false;
    if (!activity_foreground || menu_hold) return false;
    if (seeking || playback_error) return false;
    if (!playing || paused) return false;
    return true;
}

}  // namespace hongguo
