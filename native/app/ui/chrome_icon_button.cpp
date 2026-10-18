#include "chrome_icon_button.hpp"

#include "ui/brls_layout.hpp"
#include "ui/ui_theme.hpp"

#include <borealis/core/application.hpp>
#include <borealis/core/font.hpp>
#include <borealis/core/touch/tap_gesture.hpp>
#include <algorithm>
#include <cmath>
#include <nanovg.h>

namespace hongguo::ui {

MaterialIconView::MaterialIconView(const std::string& icon_utf8) : Box(brls::Axis::COLUMN), icon_(icon_utf8) {
    setFocusable(false);
    layoutIntrinsicHeight(this);
}

void MaterialIconView::setIcon(const std::string& icon_utf8) { icon_ = icon_utf8; }

void MaterialIconView::setIconSize(float size) { icon_size_ = size; }

void MaterialIconView::setIconColor(NVGcolor color) { color_ = color; }

void MaterialIconView::setCircleBackground(NVGcolor color) {
    circle_bg_ = true;
    circle_color_ = color;
}

void MaterialIconView::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
                            brls::FrameContext* ctx) {
    if (circle_bg_) {
        const float r = std::min(width, height) * 0.5f;
        nvgBeginPath(vg);
        nvgRoundedRect(vg, x, y, width, height, r);
        nvgFillColor(vg, circle_color_);
        nvgFill(vg);
    } else {
        Box::draw(vg, x, y, width, height, style, ctx);
    }
    if (icon_.empty()) return;
    nvgFontSize(vg, icon_size_);
    nvgFontFaceId(vg, brls::Application::getFont(brls::FONT_MATERIAL_ICONS));
    nvgFillColor(vg, color_);
    nvgTextAlign(vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
    nvgText(vg, x + width * 0.5f, y + height * 0.5f, icon_.c_str(), nullptr);
}

ChromeIconButton::ChromeIconButton(const std::string& icon_utf8, const std::string& caption, bool primary_play)
    : Box(brls::Axis::COLUMN), primary_play_(primary_play) {
    setAxis(brls::Axis::COLUMN);
    setFocusable(true);
    setHideHighlightBackground(true);
    setAlignItems(brls::AlignItems::CENTER);
    icon_ = new MaterialIconView(icon_utf8);
    caption_ = new brls::Label();
    caption_->setText(caption);
    caption_->setSingleLine(true);
    caption_->setHorizontalAlign(brls::HorizontalAlign::CENTER);
    caption_->setFontSize(primary_play ? 16.f : 14.f);
    layoutIntrinsicHeight(icon_);
    layoutIntrinsicHeight(caption_);
    if (primary_play_) {
        setHeight(kPrimaryTotalHeight);
        setMinHeight(kPrimaryTotalHeight);
        setWidth(kPrimaryCircle + 12.f);
        setMinWidth(kPrimaryCircle + 12.f);
        icon_->setWidth(kPrimaryCircle);
        icon_->setMinWidth(kPrimaryCircle);
        icon_->setMaxWidth(kPrimaryCircle);
        icon_->setHeight(kPrimaryCircle);
        icon_->setMinHeight(kPrimaryCircle);
        icon_->setMaxHeight(kPrimaryCircle);
        icon_->setIconSize(34.f);
    } else {
        setHeight(kSecondaryHeight);
        setMinHeight(kSecondaryHeight);
        setWidth(brls::View::AUTO);
        setMinWidth(62.f);
        icon_->setWidth(30.f);
        icon_->setMinWidth(30.f);
        icon_->setMaxWidth(30.f);
        icon_->setHeight(30.f);
        icon_->setMinHeight(30.f);
        icon_->setMaxHeight(30.f);
        icon_->setIconSize(26.f);
        caption_->setHeight(20.f);
        caption_->setMinHeight(20.f);
        caption_->setMaxHeight(20.f);
    }
    addView(icon_);
    addView(caption_);
    applyStyle();
    addGestureRecognizer(new brls::TapGestureRecognizer(this));
}

void ChromeIconButton::setVisualStyle(ChromeVisualStyle style) {
    style_ = style;
    applyStyle();
}

void ChromeIconButton::setCaption(const std::string& caption) { caption_->setText(caption); }

void ChromeIconButton::setIcon(const std::string& icon_utf8) { icon_->setIcon(icon_utf8); }

void ChromeIconButton::bindAction(ActionFn fn) {
    action_ = std::move(fn);
    registerAction("", brls::BUTTON_A, [this](brls::View*) {
        runAction();
        return true;
    });
}

void ChromeIconButton::runAction() {
    if (action_) action_();
}

brls::View* ChromeIconButton::getDefaultFocus() { return this; }

void ChromeIconButton::applyStyle() {
    const bool dark = style_ == ChromeVisualStyle::DarkOverlay;
    if (primary_play_) {
        setBackgroundColor(nvgRGBA(0, 0, 0, 0));
        setBorderThickness(0.f);
        setCornerRadius(0.f);
        icon_->setCircleBackground(theme::coral());
        icon_->setIconColor(nvgRGBA(255, 255, 255, 255));
        caption_->setTextColor(dark ? nvgRGBA(255, 255, 255, 230) : theme::ink());
        return;
    }
    setCornerRadius(10.f);
    icon_->setCircleBackground(nvgRGBA(0, 0, 0, 0));
    if (dark) {
        setBackgroundColor(nvgRGBA(255, 255, 255, 28));
        setBorderThickness(1.f);
        setBorderColor(nvgRGBA(255, 255, 255, 50));
        icon_->setIconColor(nvgRGBA(255, 255, 255, 240));
        caption_->setTextColor(nvgRGBA(255, 255, 255, 220));
    } else {
        setBackgroundColor(theme::cardBackground());
        setBorderThickness(1.f);
        setBorderColor(nvgRGBA(230, 224, 220, 255));
        icon_->setIconColor(theme::ink());
        caption_->setTextColor(theme::ink());
    }
}

}  // namespace hongguo::ui
