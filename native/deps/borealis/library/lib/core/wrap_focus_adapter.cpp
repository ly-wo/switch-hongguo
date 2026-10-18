#include "wrap_focus_adapter.hpp"

#include <borealis/core/box.hpp>
#include <borealis/core/view.hpp>
#include <hongguo/wrap_spatial_focus.hpp>
#include <yoga/Yoga.h>

namespace brls {

namespace {

hongguo::SpatialFocusDirection toSpatial(FocusDirection direction) {
    switch (direction) {
        case FocusDirection::UP:
            return hongguo::SpatialFocusDirection::Up;
        case FocusDirection::DOWN:
            return hongguo::SpatialFocusDirection::Down;
        case FocusDirection::LEFT:
            return hongguo::SpatialFocusDirection::Left;
        case FocusDirection::RIGHT:
            return hongguo::SpatialFocusDirection::Right;
    }
    return hongguo::SpatialFocusDirection::Down;
}

View* directChildContaining(Box* box, View* view) {
    while (view && view->getParent() != box) view = view->getParent();
    return view;
}

bool isFocusCandidate(View* view) {
    if (!view || view->getVisibility() != Visibility::VISIBLE || view->getAlpha() <= 0.f) return false;
    View* focus = view->getDefaultFocus();
    return focus != nullptr;
}

View* focusTargetForChild(View* child) {
    if (!child) return nullptr;
    View* focus = child->getDefaultFocus();
    if (focus) return focus;
    return nullptr;
}

}  // namespace

View* boxWrapSpatialNextFocus(Box* box, View* currentView, FocusDirection direction) {
    if (!box || YGNodeStyleGetFlexWrap(box->getYGNode()) != YGWrapWrap) return nullptr;

    View* currentChild = directChildContaining(box, currentView);
    if (!currentChild) return nullptr;

    hongguo::SpatialFocusRect current{
        currentChild->getX(), currentChild->getY(), currentChild->getWidth(), currentChild->getHeight(),
        static_cast<int>(box->getChildren().size())};
    for (size_t i = 0; i < box->getChildren().size(); ++i) {
        if (box->getChildren()[i] == currentChild) {
            current.id = static_cast<int>(i);
            break;
        }
    }

    std::vector<hongguo::SpatialFocusRect> candidates;
    for (size_t i = 0; i < box->getChildren().size(); ++i) {
        View* child = box->getChildren()[i];
        if (!isFocusCandidate(child)) continue;
        candidates.push_back(
            {child->getX(), child->getY(), child->getWidth(), child->getHeight(), static_cast<int>(i)});
    }

    const int target = hongguo::pickSpatialFocusTarget(current, candidates, toSpatial(direction));
    if (target < 0 || static_cast<size_t>(target) >= box->getChildren().size()) return nullptr;
    return focusTargetForChild(box->getChildren()[static_cast<size_t>(target)]);
}

}  // namespace brls
