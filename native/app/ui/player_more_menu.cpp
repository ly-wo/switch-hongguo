#include "player_more_menu.hpp"

#include "ui/brls_helpers.hpp"
#include "ui/brls_layout.hpp"
#include "ui/ui_theme.hpp"

#include <borealis/core/activity.hpp>
#include <borealis/core/application.hpp>
#include <borealis/core/thread.hpp>
#include <borealis/views/applet_frame.hpp>

#include <memory>

namespace hongguo::ui {

namespace {

class MoreMenuActivity : public brls::Activity {
public:
    MoreMenuActivity(brls::View* content, std::function<void()> on_closed)
        : Activity(content), on_closed_(std::move(on_closed)) {}
    ~MoreMenuActivity() override {
        if (on_closed_) on_closed_();
    }

private:
    std::function<void()> on_closed_;
};

void popMenuThenRun(std::function<void()> fn) {
    brls::Application::popActivity(brls::TransitionAnimation::NONE, [fn = std::move(fn)]() {
        brls::Threading::sync([fn]() {
            if (fn) fn();
        });
    });
}

}  // namespace

void pushPlayerMoreMenu(const PlayerMoreMenuActions& actions, bool auto_next_on, int rotation_deg,
                        std::function<void()> on_open, std::function<void()> on_closed,
                        std::function<void()> on_b_dismissed) {
    if (on_open) on_open();

    auto* col = new brls::Box(brls::Axis::COLUMN);
    layoutScrollContent(col);
    col->setPadding(16);
    theme::stylePage(col);

    auto add_row = [&](const std::string& label, std::function<void()> fn) {
        auto* row = makeButton(label);
        theme::styleChipButton(row, false);
        row->setGrow(0.f);
        layoutIntrinsicHeight(row);
        bindButtonAction(row, [fn = std::move(fn)]() { popMenuThenRun(std::move(fn)); });
        col->addView(row);
    };

    add_row("旋转视频 · " + std::to_string(rotation_deg) + "°", actions.on_rotate);
    add_row("屏幕方向", actions.on_screen_orientation);
    add_row(auto_next_on ? "连播 · 开" : "连播 · 关", actions.on_toggle_auto_next);
    add_row("重试播放", actions.on_retry);

    auto* frame = new brls::AppletFrame(col);
    frame->setTitle("更多");
    auto on_b = std::make_shared<std::function<void()>>(std::move(on_b_dismissed));
    frame->registerAction("返回", brls::BUTTON_B, [on_b](brls::View*) {
        popMenuThenRun([on_b]() {
            if (on_b && *on_b) (*on_b)();
        });
        return true;
    });
    brls::Application::pushActivity(new MoreMenuActivity(frame, std::move(on_closed)));
}

}  // namespace hongguo::ui
