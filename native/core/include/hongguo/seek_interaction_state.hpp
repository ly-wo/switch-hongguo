#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace hongguo {

class SeekInteractionState {
public:
    void setDuration(int64_t seconds) {
        duration_ = seconds > 0 ? seconds : 0;
        enabled_ = duration_ > 0;
        if (!enabled_) disable();
    }

    void disable() {
        enabled_ = false;
        duration_ = 0;
        previewing_ = false;
        preview_valid_ = false;
        display_ = live_;
    }

    void updateLive(float progress) {
        if (!std::isfinite(progress)) return;
        live_ = std::clamp(progress, 0.f, 1.f);
        if (!previewing_) display_ = live_;
    }

    bool beginPreview() {
        if (!enabled_) return false;
        previewing_ = true;
        preview_valid_ = true;
        display_ = live_;
        return true;
    }

    bool preview(float progress) {
        if (!previewing_ || !std::isfinite(progress)) {
            preview_valid_ = false;
            return false;
        }
        display_ = std::clamp(progress, 0.f, 1.f);
        return true;
    }

    std::optional<float> commitPreview() {
        if (!previewing_) return std::nullopt;
        const bool valid = enabled_ && preview_valid_ && std::isfinite(display_);
        previewing_ = false;
        preview_valid_ = false;
        if (!valid) {
            display_ = live_;
            return std::nullopt;
        }
        live_ = display_;
        return display_;
    }

    void cancelPreview() {
        previewing_ = false;
        preview_valid_ = false;
        display_ = live_;
    }

    bool enabled() const { return enabled_; }
    bool previewing() const { return previewing_; }
    float liveProgress() const { return live_; }
    float displayProgress() const { return display_; }
    int64_t durationSeconds() const { return duration_; }

private:
    int64_t duration_{0};
    float live_{0.f};
    float display_{0.f};
    bool enabled_{false};
    bool previewing_{false};
    bool preview_valid_{false};
};

}  // namespace hongguo
