#pragma once

#include <algorithm>
#include <cmath>

namespace hongguo {

struct PlayerLayoutMetrics {
    float content_w{1280.f};
    float content_h{720.f};
    float side_panel_w{370.f};
    float root_padding{12.f};
    float portrait_video_fraction{0.45f};
    bool stacked{false};
};

inline PlayerLayoutMetrics playerLayoutForContentSize(float content_w, float content_h) {
    PlayerLayoutMetrics m;
    m.content_w = content_w > 1.f ? content_w : 1280.f;
    m.content_h = content_h > 1.f ? content_h : 720.f;
    m.stacked = m.content_w < 1100.f;
    return m;
}

inline float playerLeftColumnWidth(const PlayerLayoutMetrics& m) {
    if (m.stacked) return m.content_w - m.root_padding;
    return m.content_w - m.side_panel_w - m.root_padding;
}

inline float playerPortraitVideoHeight(const PlayerLayoutMetrics& m) {
    return m.content_h * m.portrait_video_fraction;
}

inline bool playerLayoutValidLandscape(const PlayerLayoutMetrics& m) {
    if (m.stacked) return false;
    const float left = playerLeftColumnWidth(m);
    return m.side_panel_w >= 340.f && m.side_panel_w <= 390.f && left > 800.f;
}

}  // namespace hongguo
