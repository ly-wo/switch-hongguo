#include "system_status_bar.hpp"

#include "ui/brls_layout.hpp"

#include <borealis/core/application.hpp>

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace hongguo::ui {

namespace {
constexpr float kFont = 16.f;
NVGcolor kWhite() { return nvgRGBA(255, 255, 255, 235); }
NVGcolor kWhiteDim() { return nvgRGBA(255, 255, 255, 200); }
}  // namespace

SystemStatusBar::SystemStatusBar() : Box(brls::Axis::ROW) {
    setHeight(kFullscreenBarHeight);
    setMinHeight(kFullscreenBarHeight);
    setPadding(4, 10, 4, 10);
    clock_ = new brls::Label();
    battery_ = new brls::Label();
    hint_ = new brls::Label();
    for (brls::Label* l : {clock_, battery_, hint_}) {
        l->setFontSize(kFont);
        l->setSingleLine(true);
        layoutIntrinsicHeight(l);
    }
    clock_->setShrink(0.f);
    battery_->setShrink(0.f);
    hint_->setShrink(0.f);
    addView(clock_);
    addView(battery_);
    auto* spacer = new brls::Box();
    spacer->setGrow(1.f);
    addView(spacer);
    addView(hint_);
    hint_->setText("R 显示/隐藏控件 · X 退出全屏");
    applyStyle();
    refresh();
}

void SystemStatusBar::setFullscreenOverlayStyle(bool on) {
    fullscreen_style_ = on;
    applyStyle();
}

void SystemStatusBar::applyStyle() {
    const NVGcolor main = fullscreen_style_ ? kWhite() : nvgRGBA(43, 45, 52, 255);
    const NVGcolor dim = fullscreen_style_ ? kWhiteDim() : nvgRGBA(112, 116, 126, 255);
    clock_->setTextColor(main);
    battery_->setTextColor(main);
    hint_->setTextColor(dim);
    clock_->setFontSize(kFont);
    battery_->setFontSize(kFont);
    hint_->setFontSize(kFont);
}

void SystemStatusBar::refresh() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm local_tm{};
#ifdef _WIN32
    localtime_s(&local_tm, &t);
#else
    localtime_r(&t, &local_tm);
#endif
    std::ostringstream oss;
    oss << std::setfill('0') << std::setw(2) << local_tm.tm_hour << ':' << std::setw(2) << local_tm.tm_min;
    clock_->setText(oss.str());

    auto* plat = brls::Application::getPlatform();
    if (plat && plat->canShowBatteryLevel()) {
        const int pct = plat->getBatteryLevel();
        if (pct < 0 || pct > 100) {
            battery_->setText("  --%");
            return;
        }
        std::string text = "  " + std::to_string(pct) + '%';
        if (plat->isBatteryCharging()) text += " 充电";
        else if (pct <= 15) text += " !";
        battery_->setText(text);
    } else {
        battery_->setText("  --%");
    }
}

void SystemStatusBar::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
                           brls::FrameContext* ctx) {
    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm local_tm{};
#ifdef _WIN32
    localtime_s(&local_tm, &t);
#else
    localtime_r(&t, &local_tm);
#endif
    if (local_tm.tm_min != last_minute_) {
        last_minute_ = local_tm.tm_min;
        refresh();
    }
    Box::draw(vg, x, y, width, height, style, ctx);
}

brls::View* wrapContentWithStatusFooter(brls::View* content) {
    layoutFillWindow(content);
    return content;
}

}  // namespace hongguo::ui
