#pragma once

#include <functional>

namespace hongguo::ui {

struct PlayerMoreMenuActions {
    std::function<void()> on_rotate;
    std::function<void()> on_screen_orientation;
    std::function<void()> on_toggle_auto_next;
    std::function<void()> on_retry;
};

void pushPlayerMoreMenu(const PlayerMoreMenuActions& actions, bool auto_next_on, int rotation_deg,
                        std::function<void()> on_open, std::function<void()> on_closed,
                        std::function<void()> on_b_dismissed);

}  // namespace hongguo::ui
