#pragma once

#include <borealis/core/box.hpp>
#include <borealis/core/event.hpp>
#include <borealis/views/rectangle.hpp>
#include "hongguo/seek_interaction_state.hpp"

namespace hongguo::ui {

/** Seek bar: preview while dragging; commit only on release / A. Playback updates use setPlaybackProgress. */
class HongguoSeekSlider : public brls::Box {
public:
    HongguoSeekSlider();
    ~HongguoSeekSlider() override;

    void setEnabled(bool enabled);
    bool isDragging() const { return dragging_ || state_.previewing(); }

    void setPlaybackProgress(float progress_0_1);
    float previewProgress() const { return state_.displayProgress(); }

    void setDurationForSeek(int64_t duration_sec);
    void clearInteraction();

    brls::Event<float>* getCommittedEvent() { return &committed_event_; }
    brls::Event<float>* getPreviewEvent() { return &preview_event_; }

    void onLayout() override;
    brls::View* getDefaultFocus() override;
    void onChildFocusLost(brls::View* directChild, brls::View* view) override;

private:
    void setInteractiveProgress(float p, bool preview_only);
    void updateUI();
    float progressFromGlobalX(float global_x);
    void endControllerPreview(bool commit);

    brls::Rectangle* line_{nullptr};
    brls::Rectangle* line_empty_{nullptr};
    brls::Rectangle* pointer_{nullptr};
    hongguo::SeekInteractionState state_;
    bool dragging_{false};
    bool enabled_{false};
    brls::Event<float> committed_event_;
    brls::Event<float> preview_event_;
};

}  // namespace hongguo::ui
