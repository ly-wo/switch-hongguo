#pragma once

#include <cstddef>
#include <vector>

namespace hongguo {

enum class SpatialFocusDirection { Up, Down, Left, Right };

struct SpatialFocusRect {
    float x{0.f};
    float y{0.f};
    float width{0.f};
    float height{0.f};
    int id{0};
};

float spatialFocusCenterX(const SpatialFocusRect& r);
float spatialFocusCenterY(const SpatialFocusRect& r);

/** Returns candidate id or -1 when no focusable target in direction (caller should bubble). */
int pickSpatialFocusTarget(const SpatialFocusRect& current, const std::vector<SpatialFocusRect>& candidates,
                           SpatialFocusDirection direction);

}  // namespace hongguo
