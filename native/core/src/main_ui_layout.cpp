#include "hongguo/main_ui_layout.hpp"

#include <unordered_set>

namespace hongguo {

void applyYogaWrapRow(YGNodeRef node, float row_gap) {
    if (!node) return;
    YGNodeStyleSetFlexDirection(node, YGFlexDirectionRow);
    YGNodeStyleSetFlexWrap(node, YGWrapWrap);
    YGNodeStyleSetAlignItems(node, YGAlignFlexStart);
    YGNodeStyleSetAlignContent(node, YGAlignFlexStart);
    YGNodeStyleSetGap(node, YGGutterRow, row_gap);
    YGNodeStyleSetGap(node, YGGutterColumn, row_gap);
}

int yogaWrapRowLineCount(float container_width, float row_gap, const std::vector<float>& child_widths) {
    if (container_width < 1.f || child_widths.empty()) return 1;
    YGNodeRef root = YGNodeNew();
    applyYogaWrapRow(root, row_gap);
    YGNodeStyleSetWidth(root, container_width);
    YGNodeStyleSetHeight(root, 400.f);
    for (float child_w : child_widths) {
        YGNodeRef child = YGNodeNew();
        YGNodeStyleSetWidth(child, child_w);
        YGNodeStyleSetHeight(child, kCompactButtonHeight);
        YGNodeStyleSetFlexShrink(child, 0.f);
        YGNodeStyleSetFlexGrow(child, 0.f);
        YGNodeInsertChild(root, child, YGNodeGetChildCount(root));
    }
    YGNodeCalculateLayout(root, container_width, 400.f, YGDirectionLTR);
    std::unordered_set<int> lines;
    const uint32_t count = YGNodeGetChildCount(root);
    for (uint32_t i = 0; i < count; ++i) {
        const YGNodeRef child = YGNodeGetChild(root, i);
        const int line = static_cast<int>(std::lround(YGNodeLayoutGetTop(child) / 2.f));
        lines.insert(line);
    }
    YGNodeFreeRecursive(root);
    return std::max(1, static_cast<int>(lines.size()));
}

float catalogPanelFallbackWidth(float content_width, float content_height) {
    const bool portrait = isPortraitLogicalLayout(content_width, content_height);
    const float sidebar = portrait ? 0.f : kMainSidebarWidth;
    return std::max(120.f, content_width - sidebar - 40.f);
}

void applyMainNavButtonYoga(const std::vector<YGNodeRef>& nav_buttons, YGNodeRef orientation_button,
                            bool portrait) {
    const float min_h = portrait ? kCompactButtonHeight : 54.f;
    const float shrink = portrait ? 1.f : 0.f;
    for (YGNodeRef button : nav_buttons) {
        if (!button) continue;
        YGNodeStyleSetMinHeight(button, min_h);
        YGNodeStyleSetFlexShrink(button, shrink);
    }
    if (orientation_button) YGNodeStyleSetFlexShrink(orientation_button, shrink);
}

void applyMainNavYoga(YGNodeRef nav, bool portrait, float content_width) {
    if (!nav) return;
    if (portrait) {
        applyYogaWrapRow(nav, kFilterChipGap);
        YGNodeStyleSetWidth(nav, content_width);
        YGNodeStyleSetMinWidth(nav, content_width);
        YGNodeStyleSetMaxWidth(nav, content_width);
        YGNodeStyleSetHeight(nav, YGUndefined);
        YGNodeStyleSetMinHeight(nav, 108.f);
        YGNodeStyleSetMaxHeight(nav, 168.f);
        YGNodeStyleSetFlexGrow(nav, 0.f);
        YGNodeStyleSetFlexShrink(nav, 0.f);
        return;
    }
    YGNodeStyleSetFlexDirection(nav, YGFlexDirectionColumn);
    YGNodeStyleSetFlexWrap(nav, YGWrapNoWrap);
    YGNodeStyleSetWidth(nav, kMainSidebarWidth);
    YGNodeStyleSetMinWidth(nav, kMainSidebarWidth);
    YGNodeStyleSetMaxWidth(nav, kMainSidebarWidth);
    YGNodeStyleSetHeight(nav, YGUndefined);
    YGNodeStyleSetMinHeight(nav, YGUndefined);
    YGNodeStyleSetMaxHeight(nav, YGUndefined);
    YGNodeStyleSetFlexGrow(nav, 0.f);
    YGNodeStyleSetFlexShrink(nav, 0.f);
}

void applyMainShellYoga(const MainShellYogaNodes& nodes, float content_width, float content_height) {
    if (!nodes.root || !nodes.sidebar || !nodes.content) return;
    const bool portrait = isPortraitLogicalLayout(content_width, content_height);
    if (portrait) {
        YGNodeStyleSetFlexDirection(nodes.root, YGFlexDirectionColumn);
        applyMainNavYoga(nodes.sidebar, true, content_width);

        YGNodeStyleSetWidth(nodes.content, content_width);
        YGNodeStyleSetMinWidth(nodes.content, content_width);
        YGNodeStyleSetFlexGrow(nodes.content, 1.f);
        YGNodeStyleSetFlexShrink(nodes.content, 1.f);
        return;
    }

    YGNodeStyleSetFlexDirection(nodes.root, YGFlexDirectionRow);
    applyMainNavYoga(nodes.sidebar, false, content_width);

    YGNodeStyleSetWidth(nodes.content, YGUndefined);
    YGNodeStyleSetMinWidth(nodes.content, YGUndefined);
    YGNodeStyleSetFlexGrow(nodes.content, 1.f);
    YGNodeStyleSetFlexShrink(nodes.content, 1.f);
}

void applyDetailBodyYoga(YGNodeRef body, YGNodeRef recommendations, bool portrait) {
    if (!body || !recommendations) return;
    YGNodeStyleSetFlexDirection(body, portrait ? YGFlexDirectionColumn : YGFlexDirectionRow);
    if (portrait) {
        YGNodeStyleSetWidth(recommendations, YGUndefined);
        YGNodeStyleSetMinWidth(recommendations, 0.f);
        YGNodeStyleSetMaxWidth(recommendations, YGUndefined);
        YGNodeStyleSetHeight(recommendations, kDetailRecommendationsPortraitHeight);
        YGNodeStyleSetMinHeight(recommendations, kDetailRecommendationsPortraitHeight);
        YGNodeStyleSetMaxHeight(recommendations, kDetailRecommendationsPortraitHeight);
        return;
    }
    YGNodeStyleSetWidth(recommendations, kDetailRecommendationsWidth);
    YGNodeStyleSetMinWidth(recommendations, kDetailRecommendationsWidth);
    YGNodeStyleSetMaxWidth(recommendations, kDetailRecommendationsWidth);
    YGNodeStyleSetHeight(recommendations, YGUndefined);
    YGNodeStyleSetMinHeight(recommendations, 0.f);
    YGNodeStyleSetMaxHeight(recommendations, YGUndefined);
}

}  // namespace hongguo
