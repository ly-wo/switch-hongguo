#include "hongguo/orientation_mapping.hpp"

#include <cmath>
#include <cstring>

namespace hongguo {

namespace {

float ndcXFromPhysical(float px) { return px * (2.f / kSwitchPhysicalWidth) - 1.f; }

float ndcYFromPhysical(float py) { return 1.f - py * (2.f / kSwitchPhysicalHeight); }

float physicalXFromNdc(float ndc_x) { return (ndc_x + 1.f) * 0.5f * kSwitchPhysicalWidth; }

float physicalYFromNdc(float ndc_y) { return (1.f - ndc_y) * 0.5f * kSwitchPhysicalHeight; }

float logicalXFromNdc(float ndc_x, float logical_width) { return (ndc_x + 1.f) * 0.5f * logical_width; }

float logicalYFromNdc(float ndc_y, float logical_height) { return (1.f - ndc_y) * 0.5f * logical_height; }

}  // namespace

std::pair<float, float> mapLogicalPointToPhysical(ScreenOrientationMode mode, float logical_x, float logical_y) {
    switch (mode) {
        case ScreenOrientationMode::Landscape:
            return {logical_x, logical_y};
        case ScreenOrientationMode::PortraitClockwise:
            return {logical_y, kSwitchPhysicalHeight - logical_x};
        case ScreenOrientationMode::PortraitCounterClockwise:
            return {kSwitchPhysicalWidth - logical_y, logical_x};
    }
    return {logical_x, logical_y};
}

void orientationNanoVgTransform(ScreenOrientationMode mode, float out[6]) {
    out[0] = 1.f;
    out[1] = 0.f;
    out[2] = 0.f;
    out[3] = 1.f;
    out[4] = 0.f;
    out[5] = 0.f;
    if (mode == ScreenOrientationMode::PortraitClockwise) {
        out[0] = 0.f;
        out[1] = -1.f;
        out[2] = 1.f;
        out[3] = 0.f;
        out[4] = 0.f;
        out[5] = kSwitchPhysicalHeight;
    } else if (mode == ScreenOrientationMode::PortraitCounterClockwise) {
        out[0] = 0.f;
        out[1] = 1.f;
        out[2] = -1.f;
        out[3] = 0.f;
        out[4] = kSwitchPhysicalWidth;
        out[5] = 0.f;
    }
}

void transformMpvVerticesToPhysicalNdc(const float canonical[kMpvVertexFloatCount], ScreenOrientationMode mode,
                                       float logical_width, float logical_height, float out[kMpvVertexFloatCount]) {
    std::memcpy(out, canonical, sizeof(float) * kMpvVertexFloatCount);
    if (mode == ScreenOrientationMode::Landscape) return;

    for (int i = 0; i < 4; ++i) {
        const int base = i * kMpvVertexStrideFloats;
        const float lx = logicalXFromNdc(canonical[base + 0], logical_width);
        const float ly = logicalYFromNdc(canonical[base + 1], logical_height);
        const auto phys = mapLogicalPointToPhysical(mode, lx, ly);
        out[base + 0] = ndcXFromPhysical(phys.first);
        out[base + 1] = ndcYFromPhysical(phys.second);
    }
}

}  // namespace hongguo
