#pragma once

namespace hongguo {

enum class PlayerChromeFocusTarget { PlayButton, PlayerSurface };

/** Where player chrome should move focus after fullscreen / overlay transitions. */
inline PlayerChromeFocusTarget playerChromeFocusTarget(bool fullscreen, bool overlay_visible) {
    if (fullscreen && !overlay_visible) return PlayerChromeFocusTarget::PlayerSurface;
    return PlayerChromeFocusTarget::PlayButton;
}

}  // namespace hongguo
