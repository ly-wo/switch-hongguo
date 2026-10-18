#include "player_seek_controller.hpp"

#include "hongguo/public_social.hpp"
#include "hongguo/seek_mapping.hpp"

namespace hongguo::ui {

void PlayerSeekController::bind(HongguoSeekSlider* slider, brls::Label* elapsed, brls::Label* total) {
    slider_ = slider;
    elapsed_ = elapsed;
    total_ = total;
    if (!slider_) return;
    slider_->getCommittedEvent()->subscribe([this](float p) { onCommitted(p); });
    slider_->getPreviewEvent()->subscribe([this](float p) { onPreview(p); });
}

void PlayerSeekController::setDurationKnown(bool known, int64_t duration_sec) {
    duration_known_ = known;
    duration_ = duration_sec;
    if (slider_) {
        slider_->setDurationForSeek(duration_sec);
        slider_->setEnabled(known && duration_sec > 0);
        if (!known) slider_->clearInteraction();
    }
    if (total_) total_->setText(known && duration_sec > 0 ? hongguo::formatPlaybackTime(duration_sec) : "--:--");
    if (!known && elapsed_) elapsed_->setText("--:--");
}

void PlayerSeekController::syncFromPlayback(int64_t position_sec, int64_t duration_sec) {
    if (!slider_ || !duration_known_ || duration_sec <= 0) return;
    duration_ = duration_sec;
    slider_->setDurationForSeek(duration_sec);
    slider_->setEnabled(true);
    if (total_) total_->setText(hongguo::formatPlaybackTime(duration_sec));
    const float p = hongguo::seekProgressFromSeconds(position_sec, duration_sec);
    playback_progress_ = p;
    // The slider records live progress even while its preview display is frozen.
    slider_->setPlaybackProgress(p);
    if (!slider_->isDragging() && !pending_seek_ && elapsed_)
        elapsed_->setText(hongguo::formatPlaybackTime(position_sec));
}

void PlayerSeekController::cancelPending() {
    pending_seek_ = false;
    if (slider_) {
        slider_->clearInteraction();
        if (duration_known_ && duration_ > 0) slider_->setPlaybackProgress(playback_progress_);
    }
}

void PlayerSeekController::onCommitted(float progress_0_1) {
    if (!duration_known_ || duration_ <= 0 || !on_seek_) return;
    pending_seek_ = true;
    const int64_t target = hongguo::seekSecondsFromProgress(progress_0_1, duration_);
    playback_progress_ = progress_0_1;
    on_seek_(target);
    pending_seek_ = false;
    if (elapsed_) elapsed_->setText(hongguo::formatPlaybackTime(target));
}

void PlayerSeekController::onPreview(float progress_0_1) {
    if (!duration_known_ || duration_ <= 0 || !elapsed_) return;
    const int64_t pos = hongguo::seekSecondsFromProgress(progress_0_1, duration_);
    elapsed_->setText(hongguo::formatPlaybackTime(pos));
}

}  // namespace hongguo::ui
