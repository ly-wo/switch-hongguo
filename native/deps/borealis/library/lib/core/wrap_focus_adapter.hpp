#pragma once

#include <borealis/core/view.hpp>

namespace brls {

class Box;

View* boxWrapSpatialNextFocus(Box* box, View* currentView, FocusDirection direction);

}  // namespace brls
