#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace hongguo {

inline float seekTrackPadding(float track_width, float knob_width) {
    return std::max(1.f, track_width - knob_width);
}

/** Map global X within slider bounds to progress [0,1]. */
inline float seekProgressFromGlobalX(float global_x, float slider_x, float slider_width, float knob_width) {
    const float padding = seekTrackPadding(slider_width, knob_width);
    const float local = global_x - slider_x - knob_width * 0.5f;
    const float p = local / padding;
    if (!std::isfinite(p)) return 0.f;
    return std::clamp(p, 0.f, 1.f);
}

inline float seekProgressFromPanDelta(float start_progress, float delta_x, float slider_width, float knob_width) {
    const float padding = seekTrackPadding(slider_width, knob_width);
    const float p = start_progress + delta_x / padding;
    if (!std::isfinite(p)) return start_progress;
    return std::clamp(p, 0.f, 1.f);
}

inline int64_t seekSecondsFromProgress(float progress_0_1, int64_t duration_sec) {
    if (duration_sec <= 0) return 0;
    if (progress_0_1 <= 0.f) return 0;
    if (progress_0_1 >= 1.f) return duration_sec;
    const double sec = static_cast<double>(progress_0_1) * static_cast<double>(duration_sec);
    return static_cast<int64_t>(sec);
}

inline float seekProgressFromSeconds(int64_t position_sec, int64_t duration_sec) {
    if (duration_sec <= 0) return 0.f;
    const double p = static_cast<double>(position_sec) / static_cast<double>(duration_sec);
    if (!std::isfinite(p)) return 0.f;
    return static_cast<float>(std::clamp(p, 0.0, 1.0));
}

inline float seekControllerStepProgress(int64_t duration_sec, int step_seconds) {
    if (duration_sec <= 0 || step_seconds <= 0) return 0.01f;
    return static_cast<float>(step_seconds) / static_cast<float>(duration_sec);
}

}  // namespace hongguo
