#include "hongguo/wrap_spatial_focus.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace hongguo {

float spatialFocusCenterX(const SpatialFocusRect& r) { return r.x + r.width * 0.5f; }

float spatialFocusCenterY(const SpatialFocusRect& r) { return r.y + r.height * 0.5f; }

namespace {

constexpr float kEpsilon = 0.5f;

bool inDirection(const SpatialFocusRect& current, const SpatialFocusRect& candidate, SpatialFocusDirection direction) {
    switch (direction) {
        case SpatialFocusDirection::Up:
            return candidate.y + candidate.height <= current.y + kEpsilon;
        case SpatialFocusDirection::Down:
            return candidate.y >= current.y + current.height - kEpsilon;
        case SpatialFocusDirection::Left:
            return candidate.x + candidate.width <= current.x + kEpsilon;
        case SpatialFocusDirection::Right:
            return candidate.x >= current.x + current.width - kEpsilon;
    }
    return false;
}

float primaryDistance(const SpatialFocusRect& current, const SpatialFocusRect& candidate, SpatialFocusDirection direction) {
    switch (direction) {
        case SpatialFocusDirection::Up:
            return current.y - (candidate.y + candidate.height);
        case SpatialFocusDirection::Down:
            return candidate.y - (current.y + current.height);
        case SpatialFocusDirection::Left:
            return current.x - (candidate.x + candidate.width);
        case SpatialFocusDirection::Right:
            return candidate.x - (current.x + current.width);
    }
    return std::numeric_limits<float>::max();
}

float crossDistance(const SpatialFocusRect& current, const SpatialFocusRect& candidate, SpatialFocusDirection direction) {
    if (direction == SpatialFocusDirection::Up || direction == SpatialFocusDirection::Down)
        return std::abs(spatialFocusCenterX(candidate) - spatialFocusCenterX(current));
    return std::abs(spatialFocusCenterY(candidate) - spatialFocusCenterY(current));
}

}  // namespace

int pickSpatialFocusTarget(const SpatialFocusRect& current, const std::vector<SpatialFocusRect>& candidates,
                           SpatialFocusDirection direction) {
    int best_id = -1;
    float best_primary = std::numeric_limits<float>::max();
    float best_cross = std::numeric_limits<float>::max();
    for (const auto& candidate : candidates) {
        if (candidate.id == current.id) continue;
        if (!inDirection(current, candidate, direction)) continue;
        const float primary = primaryDistance(current, candidate, direction);
        if (primary < -kEpsilon) continue;
        const float cross = crossDistance(current, candidate, direction);
        if (primary < best_primary - kEpsilon || (std::abs(primary - best_primary) <= kEpsilon && cross < best_cross)) {
            best_primary = primary;
            best_cross = cross;
            best_id = candidate.id;
        }
    }
    return best_id;
}

}  // namespace hongguo
