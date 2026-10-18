#pragma once

#include <borealis/core/box.hpp>
#include <borealis/views/label.hpp>

namespace hongguo::ui {

class SystemStatusBar : public brls::Box {
public:
    SystemStatusBar();
    void setFullscreenOverlayStyle(bool on);
    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
              brls::FrameContext* ctx) override;

    static constexpr float kFullscreenBarHeight = 32.f;

private:
    void refresh();
    void applyStyle();
    brls::Label* clock_{nullptr};
    brls::Label* battery_{nullptr};
    brls::Label* hint_{nullptr};
    int last_minute_{-1};
    bool fullscreen_style_{false};
};

brls::View* wrapContentWithStatusFooter(brls::View* content);

}  // namespace hongguo::ui
