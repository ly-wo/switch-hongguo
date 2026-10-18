#pragma once

#include <borealis/core/box.hpp>
#include <borealis/views/label.hpp>
#include <functional>
#include <string>

namespace hongguo::ui {

enum class ChromeVisualStyle { Light, DarkOverlay };

class MaterialIconView : public brls::Box {
public:
    explicit MaterialIconView(const std::string& icon_utf8);
    void setIcon(const std::string& icon_utf8);
    void setIconSize(float size);
    void setIconColor(NVGcolor color);
    void setCircleBackground(NVGcolor color);
    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
              brls::FrameContext* ctx) override;

private:
    std::string icon_;
    float icon_size_{28.f};
    NVGcolor color_{0, 0, 0, 1};
    bool circle_bg_{false};
    NVGcolor circle_color_{0, 0, 0, 0};
};

class ChromeIconButton : public brls::Box {
public:
    using ActionFn = std::function<void()>;

    ChromeIconButton(const std::string& icon_utf8, const std::string& caption, bool primary_play = false);
    void setVisualStyle(ChromeVisualStyle style);
    void setCaption(const std::string& caption);
    void setIcon(const std::string& icon_utf8);
    void bindAction(ActionFn fn);
    brls::View* getDefaultFocus() override;

    static constexpr float kSecondaryHeight = 58.f;
    static constexpr float kPrimaryTotalHeight = 82.f;
    static constexpr float kPrimaryCircle = 56.f;

private:
    void runAction();
    void applyStyle();

    MaterialIconView* icon_{nullptr};
    brls::Label* caption_{nullptr};
    bool primary_play_{false};
    ChromeVisualStyle style_{ChromeVisualStyle::Light};
    ActionFn action_;
};

}  // namespace hongguo::ui
