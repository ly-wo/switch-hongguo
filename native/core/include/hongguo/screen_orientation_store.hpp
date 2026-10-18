#pragma once

#include "hongguo/screen_orientation.hpp"

#include "hongguo/screen_orientation.hpp"

hongguo::ScreenOrientationStore& hongguoOrientationStore();
void hongguoApplyScreenOrientation(hongguo::ScreenOrientationMode mode, bool persist);
hongguo::ScreenOrientationMode hongguo_frame_orientation_current_mode_enum(void);
