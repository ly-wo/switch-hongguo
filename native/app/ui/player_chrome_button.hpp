#pragma once

#include <borealis/views/button.hpp>
#include <nanovg.h>
#include <string>

namespace hongguo::ui {

enum class ChromeButtonKind { Normal, PrimaryPlay, Selected };

brls::Button* makeChromeButton(const std::string& icon_utf8, const std::string& caption,
                               ChromeButtonKind kind = ChromeButtonKind::Normal);
void styleChromeButton(brls::Button* button, ChromeButtonKind kind, bool focused = false);
NVGcolor playerTransportBackground();

}  // namespace hongguo::ui
