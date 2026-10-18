#include "hongguo/orientation_mapping.hpp"
#include "hongguo/test_assert.hpp"

#include <cmath>
#include <cstring>
#include <iostream>

int main() {
    using hongguo::ScreenOrientationMode;

    const float canonical[hongguo::kMpvVertexFloatCount] = {
        0.5f,  -0.5f, 0.f, 1.f, 1.f, 0.5f,  0.5f,  0.f, 1.f, 0.f,
        -0.5f, 0.5f,  0.f, 0.f, 0.f, -0.5f, -0.5f, 0.f, 0.f, 1.f,
    };
    float draw[hongguo::kMpvVertexFloatCount];

    hongguo::transformMpvVerticesToPhysicalNdc(canonical, ScreenOrientationMode::Landscape, 1280.f, 720.f, draw);
    HONGGUO_TEST_ASSERT(std::memcmp(canonical, draw, sizeof(canonical)) == 0);

    hongguo::transformMpvVerticesToPhysicalNdc(canonical, ScreenOrientationMode::PortraitClockwise, 720.f, 1280.f,
                                               draw);
    for (int i = 0; i < 4; ++i) {
        const int base = i * hongguo::kMpvVertexStrideFloats;
        HONGGUO_TEST_ASSERT(std::abs(draw[base + 2] - canonical[base + 2]) < 1e-6f);
        HONGGUO_TEST_ASSERT(std::abs(draw[base + 3] - canonical[base + 3]) < 1e-6f);
        HONGGUO_TEST_ASSERT(std::abs(draw[base + 4] - canonical[base + 4]) < 1e-6f);
    }
    HONGGUO_TEST_ASSERT(std::abs(draw[0] - canonical[0]) > 1e-4f || std::abs(draw[1] - canonical[1]) > 1e-4f);

    hongguo::transformMpvVerticesToPhysicalNdc(canonical, ScreenOrientationMode::PortraitCounterClockwise, 720.f,
                                               1280.f, draw);
    HONGGUO_TEST_ASSERT(std::abs(draw[0] - canonical[0]) > 1e-4f);

    for (int pass = 0; pass < 3; ++pass) {
        hongguo::transformMpvVerticesToPhysicalNdc(canonical, ScreenOrientationMode::PortraitClockwise, 720.f, 1280.f,
                                                   draw);
        float again[hongguo::kMpvVertexFloatCount];
        hongguo::transformMpvVerticesToPhysicalNdc(canonical, ScreenOrientationMode::PortraitClockwise, 720.f, 1280.f,
                                                 again);
        HONGGUO_TEST_ASSERT(std::memcmp(draw, again, sizeof(draw)) == 0);
    }

    hongguo::transformMpvVerticesToPhysicalNdc(canonical, ScreenOrientationMode::PortraitClockwise, 720.f, 1280.f,
                                               draw);
    hongguo::transformMpvVerticesToPhysicalNdc(canonical, ScreenOrientationMode::PortraitCounterClockwise, 720.f,
                                               1280.f, draw);
    hongguo::transformMpvVerticesToPhysicalNdc(canonical, ScreenOrientationMode::Landscape, 1280.f, 720.f, draw);
    HONGGUO_TEST_ASSERT(std::memcmp(canonical, draw, sizeof(canonical)) == 0);

    std::cout << "mpv_orientation_vertex_test: ok\n";
    return 0;
}
