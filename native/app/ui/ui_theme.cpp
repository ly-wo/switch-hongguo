#include "ui_theme.hpp"

#include "hongguo/main_ui_layout.hpp"

namespace hongguo::ui::theme {

NVGcolor pageBackground() { return nvgRGBA(250, 250, 248, 255); }
NVGcolor cardBackground() { return nvgRGBA(255, 255, 255, 255); }
NVGcolor coral() { return nvgRGBA(244, 112, 96, 255); }
NVGcolor coralSoft() { return nvgRGBA(255, 235, 231, 255); }
NVGcolor ink() { return nvgRGBA(43, 45, 52, 255); }
NVGcolor muted() { return nvgRGBA(112, 116, 126, 255); }
NVGcolor transportDark() { return nvgRGBA(18, 18, 20, 215); }

void stylePage(brls::Box* page) {
    if (page) page->setBackgroundColor(pageBackground());
}

void styleLabel(brls::Label* label, bool muted_text) {
    if (!label) return;
    label->setTextColor(muted_text ? muted() : ink());
}

void styleChipButton(brls::Button* button, bool selected) {
    if (!button) return;
    button->setTextColor(selected ? coral() : ink());
    button->setBackgroundColor(selected ? coralSoft() : cardBackground());
    button->setCornerRadius(8.f);
    button->setPadding(hongguo::kCompactButtonPaddingY, hongguo::kCompactButtonPaddingX,
                       hongguo::kCompactButtonPaddingY, hongguo::kCompactButtonPaddingX);
    button->setHeight(hongguo::kCompactButtonHeight);
    button->setMinHeight(hongguo::kCompactButtonHeight);
}

}  // namespace hongguo::ui::theme
