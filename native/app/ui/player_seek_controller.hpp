#pragma once

#include "hongguo_seek_slider.hpp"

#include <borealis/views/label.hpp>
#include <functional>

namespace hongguo::ui {

class PlayerSeekController {
public:
    void bind(HongguoSeekSlider* slider, brls::Label* elapsed, brls::Label* total);
    void setDurationKnown(bool known, int64_t duration_sec);
    void syncFromPlayback(int64_t position_sec, int64_t duration_sec);
    void cancelPending();
    void setOnSeek(std::function<void(int64_t)> cb) { on_seek_ = std::move(cb); }

private:
    void onCommitted(float progress_0_1);
    void onPreview(float progress_0_1);

    HongguoSeekSlider* slider_{nullptr};
    brls::Label* elapsed_{nullptr};
    brls::Label* total_{nullptr};
    std::function<void(int64_t)> on_seek_;
    int64_t duration_{0};
    bool duration_known_{false};
    bool pending_seek_{false};
    float playback_progress_{0.f};
};

}  // namespace hongguo::ui
