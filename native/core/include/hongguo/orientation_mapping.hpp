#pragma once

#include "hongguo/screen_orientation.hpp"

namespace hongguo {

inline constexpr int kMpvVertexStrideFloats = 5;
inline constexpr int kMpvVertexFloatCount = 20;

/** Logical UI point → physical framebuffer pixels (top-left origin, y down). */
std::pair<float, float> mapLogicalPointToPhysical(ScreenOrientationMode mode, float logical_x, float logical_y);

/** Copy canonical interleaved MPV vertices and rotate XY into physical NDC; UV/Z unchanged. */
void transformMpvVerticesToPhysicalNdc(const float canonical[kMpvVertexFloatCount], ScreenOrientationMode mode,
                                       float logical_width, float logical_height, float out[kMpvVertexFloatCount]);

/** NanoVG 2x3 matrix mapping logical coordinates into physical space (matches MPV XY path). */
void orientationNanoVgTransform(ScreenOrientationMode mode, float out[6]);

inline bool isPortraitLogicalLayout(float logical_width, float logical_height) {
    return logical_width + 0.5f < logical_height;
}

}  // namespace hongguo
