#pragma once

#include <borealis/views/button.hpp>
#include <borealis/views/label.hpp>
#include <nanovg.h>

namespace hongguo::ui::theme {

NVGcolor pageBackground();
NVGcolor cardBackground();
NVGcolor coral();
NVGcolor coralSoft();
NVGcolor ink();
NVGcolor muted();
NVGcolor transportDark();

void stylePage(brls::Box* page);
void styleLabel(brls::Label* label, bool muted_text = false);
void styleChipButton(brls::Button* button, bool selected = false);

}  // namespace hongguo::ui::theme
