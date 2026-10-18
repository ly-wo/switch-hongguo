#include "hongguo_seek_slider.hpp"

#include "hongguo/seek_mapping.hpp"

#include <borealis/core/application.hpp>
#include <borealis/core/touch/pan_gesture.hpp>
#include <borealis/core/touch/tap_gesture.hpp>
#include <borealis/views/rectangle.hpp>

namespace hongguo::ui {

namespace {
constexpr int kControllerStepSec = 5;
}

HongguoSeekSlider::HongguoSeekSlider() {
    line_ = new brls::Rectangle();
    line_empty_ = new brls::Rectangle();
    pointer_ = new brls::Rectangle();
    line_->detach();
    line_empty_->detach();
    pointer_->detach();

    setHeight(44);
    line_->setHeight(8);
    line_->setCornerRadius(4.f);
    line_empty_->setHeight(8);
    line_empty_->setCornerRadius(4.f);
    pointer_->setWidth(36);
    pointer_->setHeight(36);
    pointer_->setCornerRadius(18);
    pointer_->setFocusable(true);
    pointer_->setHighlightCornerRadius(20);

    brls::Theme theme = brls::Application::getTheme();
    line_->setColor(theme["brls/slider/line_filled"]);
    line_empty_->setColor(theme["brls/slider/line_empty"]);
    pointer_->setColor(theme["brls/slider/pointer_color"]);

    addView(pointer_);
    addView(line_);
    addView(line_empty_);

    pointer_->registerAction(
        "seek-commit", brls::BUTTON_A,
        [this](brls::View*) {
            if (!enabled_) return false;
            if (state_.previewing()) {
                endControllerPreview(true);
                return true;
            }
            return false;
        },
        true, false);

    pointer_->registerAction(
        "seek-cancel", brls::BUTTON_B,
        [this](brls::View*) {
            if (state_.previewing()) {
                endControllerPreview(false);
                return true;
            }
            if (dragging_) {
                dragging_ = false;
                state_.cancelPreview();
                preview_event_.fire(state_.liveProgress());
                updateUI();
                return true;
            }
            return false;
        },
        true, true);

    pointer_->registerAction(
        "seek-left", brls::BUTTON_NAV_LEFT,
        [this](brls::View*) {
            if (!enabled_) return false;
            if (!state_.previewing()) state_.beginPreview();
            const float step = hongguo::seekControllerStepProgress(state_.durationSeconds(), kControllerStepSec);
            setInteractiveProgress(state_.displayProgress() - step, true);
            return true;
        },
        true, true);

    pointer_->registerAction(
        "seek-right", brls::BUTTON_NAV_RIGHT,
        [this](brls::View*) {
            if (!enabled_) return false;
            if (!state_.previewing()) state_.beginPreview();
            const float step = hongguo::seekControllerStepProgress(state_.durationSeconds(), kControllerStepSec);
            setInteractiveProgress(state_.displayProgress() + step, true);
            return true;
        },
        true, true);

    pointer_->registerAction(
        "seek-up", brls::BUTTON_NAV_UP,
        [this](brls::View*) {
            if (state_.previewing()) endControllerPreview(false);
            return false;
        },
        true, true);

    pointer_->registerAction(
        "seek-down", brls::BUTTON_NAV_DOWN,
        [this](brls::View*) {
            if (state_.previewing()) endControllerPreview(false);
            return false;
        },
        true, true);

    auto panHandler = [this](brls::PanGestureStatus status, brls::Sound* sound) {
        if (!enabled_) return;
        brls::Application::giveFocus(pointer_);
        if (status.state == brls::GestureState::START) {
            dragging_ = true;
            state_.beginPreview();
        } else if (status.state == brls::GestureState::UNSURE) {
            *sound = brls::SOUND_FOCUS_CHANGE;
            return;
        } else if (status.state == brls::GestureState::INTERRUPTED || status.state == brls::GestureState::FAILED) {
            dragging_ = false;
            state_.cancelPreview();
            preview_event_.fire(state_.liveProgress());
            *sound = brls::SOUND_TOUCH_UNFOCUS;
            updateUI();
            return;
        }
        const float p = progressFromGlobalX(status.position.x);
        setInteractiveProgress(p, true);
        if (status.state == brls::GestureState::END) {
            dragging_ = false;
            if (auto committed = state_.commitPreview()) committed_event_.fire(*committed);
            brls::Application::getPlatform()->getAudioPlayer()->play(brls::SOUND_SLIDER_RELEASE);
        }
    };

    addGestureRecognizer(new brls::PanGestureRecognizer(panHandler, brls::PanAxis::HORIZONTAL));

    addGestureRecognizer(new brls::TapGestureRecognizer([this](brls::TapGestureStatus status, brls::Sound*) {
        if (!enabled_ || status.state != brls::GestureState::END) return;
        const float p = progressFromGlobalX(status.position.x);
        state_.beginPreview();
        setInteractiveProgress(p, true);
        if (auto committed = state_.commitPreview()) committed_event_.fire(*committed);
    }));
}

HongguoSeekSlider::~HongguoSeekSlider() = default;

void HongguoSeekSlider::setDurationForSeek(int64_t duration_sec) { state_.setDuration(duration_sec); }

void HongguoSeekSlider::setEnabled(bool enabled) {
    enabled_ = enabled;
    pointer_->setAlpha(enabled ? 1.f : 0.35f);
    if (!enabled) state_.disable();
    updateUI();
}

void HongguoSeekSlider::clearInteraction() {
    dragging_ = false;
    state_.cancelPreview();
    updateUI();
}

void HongguoSeekSlider::setPlaybackProgress(float p) {
    if (!enabled_) return;
    state_.updateLive(p);
    updateUI();
}

void HongguoSeekSlider::setInteractiveProgress(float p, bool preview_only) {
    if (!state_.previewing()) state_.beginPreview();
    if (!state_.preview(p)) return;
    preview_event_.fire(state_.displayProgress());
    if (!preview_only) {
        if (auto committed = state_.commitPreview()) committed_event_.fire(*committed);
    }
    updateUI();
}

float HongguoSeekSlider::progressFromGlobalX(float global_x) {
    return hongguo::seekProgressFromGlobalX(global_x, getX(), getWidth(), pointer_->getWidth());
}

void HongguoSeekSlider::endControllerPreview(bool commit) {
    if (commit) {
        if (auto committed = state_.commitPreview()) committed_event_.fire(*committed);
    } else {
        state_.cancelPreview();
        preview_event_.fire(state_.liveProgress());
        updateUI();
    }
}

void HongguoSeekSlider::onLayout() {
    Box::onLayout();
    updateUI();
}

brls::View* HongguoSeekSlider::getDefaultFocus() { return pointer_; }

void HongguoSeekSlider::onChildFocusLost(brls::View* directChild, brls::View* view) {
    Box::onChildFocusLost(directChild, view);
    if (directChild == pointer_ && state_.previewing()) endControllerPreview(false);
}

void HongguoSeekSlider::updateUI() {
    if (getWidth() < 1.f) return;
    const float padding = hongguo::seekTrackPadding(getWidth(), pointer_->getWidth());
    const float line_y = getHeight() / 2.f - line_->getHeight() / 2.f;
    const float progress = state_.displayProgress();
    const float filled = padding * progress;
    line_->setDetachedPosition(pointer_->getWidth() / 2.f, line_y);
    line_->setWidth(filled);
    const float tail_x = filled + pointer_->getWidth() / 2.f;
    line_empty_->setDetachedPosition(tail_x, line_y);
    line_empty_->setWidth(std::max(0.f, padding * (1.f - progress)));
    pointer_->setDetachedPosition(tail_x - pointer_->getWidth() / 2.f, getHeight() / 2.f - pointer_->getHeight() / 2.f);
}

}  // namespace hongguo::ui
