#include "player_chrome_button.hpp"

#include "ui/brls_layout.hpp"

#include <borealis/core/application.hpp>
#include <nanovg.h>

namespace hongguo::ui {

namespace {
NVGcolor kPorcelain() { return nvgRGBA(255, 252, 250, 255); }
NVGcolor kCoral() { return nvgRGBA(244, 112, 96, 255); }
NVGcolor kCoralSoft() { return nvgRGBA(255, 235, 231, 255); }
NVGcolor kInk() { return nvgRGBA(48, 42, 40, 255); }
NVGcolor kMuted() { return nvgRGBA(120, 112, 108, 255); }
NVGcolor kTransportBg() { return nvgRGBA(18, 18, 20, 210); }
}  // namespace

NVGcolor playerTransportBackground() { return kTransportBg(); }

brls::Button* makeChromeButton(const std::string& icon_utf8, const std::string& caption,
                               ChromeButtonKind kind) {
    auto* b = new brls::Button();
    b->setText(icon_utf8 + "\n" + caption);
    b->setFontSize(kind == ChromeButtonKind::PrimaryPlay ? 26.f : 20.f);
    b->setWidth(brls::View::AUTO);
    b->setMinWidth(kind == ChromeButtonKind::PrimaryPlay ? 72.f : 58.f);
    layoutIntrinsicHeight(b);
    if (kind == ChromeButtonKind::PrimaryPlay) {
        b->setHeight(72.f);
        b->setMinHeight(72.f);
        b->setCornerRadius(36.f);
    } else {
        b->setHeight(52.f);
        b->setMinHeight(52.f);
        b->setCornerRadius(10.f);
    }
    b->setHideHighlightBackground(true);
    styleChromeButton(b, kind);
    return b;
}

void styleChromeButton(brls::Button* button, ChromeButtonKind kind, bool focused) {
    if (!button) return;
    switch (kind) {
        case ChromeButtonKind::PrimaryPlay:
            button->setBackgroundColor(kCoral());
            button->setTextColor(nvgRGBA(255, 255, 255, 255));
            button->setBorderThickness(0.f);
            break;
        case ChromeButtonKind::Selected:
            button->setBackgroundColor(kCoralSoft());
            button->setTextColor(kCoral());
            button->setBorderThickness(focused ? 2.f : 1.f);
            button->setBorderColor(kCoral());
            break;
        case ChromeButtonKind::Normal:
        default:
            button->setBackgroundColor(kPorcelain());
            button->setTextColor(focused ? kCoral() : kInk());
            button->setBorderThickness(focused ? 2.f : 1.f);
            button->setBorderColor(focused ? kCoral() : nvgRGBA(230, 224, 220, 255));
            break;
    }
}

}  // namespace hongguo::ui
