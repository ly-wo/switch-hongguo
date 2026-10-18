#include "hongguo/orientation_mapping.hpp"
#include "hongguo/screen_orientation.hpp"
#include "hongguo/test_assert.hpp"

#include <cmath>
#include <fstream>
#include <iostream>

namespace {

using hongguo::ScreenOrientationMode;

void assertNavRemap(ScreenOrientationMode mode, bool in_up, bool in_right, bool in_down, bool in_left, bool out_up,
                    bool out_right, bool out_down, bool out_left) {
    bool up = in_up;
    bool right = in_right;
    bool down = in_down;
    bool left = in_left;
    hongguo::remapNavigation(mode, up, right, down, left);
    HONGGUO_TEST_ASSERT(up == out_up && right == out_right && down == out_down && left == out_left);
}

void assertAnalogMatchesNav(ScreenOrientationMode mode, float stick_x, float stick_y, bool out_up, bool out_right,
                            bool out_down, bool out_left) {
    float axis_x = stick_x;
    float axis_y = stick_y;
    hongguo::remapAnalog(mode, axis_x, axis_y);
    bool up = false;
    bool right = false;
    bool down = false;
    bool left = false;
    if (axis_x > 0.5f) right = true;
    if (axis_x < -0.5f) left = true;
    if (axis_y > 0.5f) down = true;
    if (axis_y < -0.5f) up = true;
    HONGGUO_TEST_ASSERT(up == out_up && right == out_right && down == out_down && left == out_left);
}

void testCwCardinals() {
    // Borealis Switch: LEFT_X right+, LEFT_Y down+ (screen space).
    assertNavRemap(ScreenOrientationMode::PortraitClockwise, true, false, false, false, false, true, false, false);
    assertAnalogMatchesNav(ScreenOrientationMode::PortraitClockwise, 0.f, -1.f, false, true, false, false);
    assertNavRemap(ScreenOrientationMode::PortraitClockwise, false, false, true, false, false, false, false, true);
    assertAnalogMatchesNav(ScreenOrientationMode::PortraitClockwise, 0.f, 1.f, false, false, false, true);
    assertNavRemap(ScreenOrientationMode::PortraitClockwise, false, true, false, false, false, false, true, false);
    assertAnalogMatchesNav(ScreenOrientationMode::PortraitClockwise, 1.f, 0.f, false, false, true, false);
    assertNavRemap(ScreenOrientationMode::PortraitClockwise, false, false, false, true, true, false, false, false);
    assertAnalogMatchesNav(ScreenOrientationMode::PortraitClockwise, -1.f, 0.f, true, false, false, false);
}

void testCcwCardinals() {
    assertNavRemap(ScreenOrientationMode::PortraitCounterClockwise, true, false, false, false, false, false, false,
                   true);
    assertAnalogMatchesNav(ScreenOrientationMode::PortraitCounterClockwise, 0.f, -1.f, false, false, false, true);
    assertNavRemap(ScreenOrientationMode::PortraitCounterClockwise, false, false, true, false, false, true, false,
                   false);
    assertAnalogMatchesNav(ScreenOrientationMode::PortraitCounterClockwise, 0.f, 1.f, false, true, false, false);
    assertNavRemap(ScreenOrientationMode::PortraitCounterClockwise, false, true, false, false, true, false, false,
                   false);
    assertAnalogMatchesNav(ScreenOrientationMode::PortraitCounterClockwise, 1.f, 0.f, true, false, false, false);
    assertNavRemap(ScreenOrientationMode::PortraitCounterClockwise, false, false, false, true, false, false, true,
                   false);
    assertAnalogMatchesNav(ScreenOrientationMode::PortraitCounterClockwise, -1.f, 0.f, false, false, true, false);
}

}  // namespace

int main() {
    const auto land = hongguo::metricsFor(ScreenOrientationMode::Landscape);
    HONGGUO_TEST_ASSERT(land.logical_width == 1280.f && land.logical_height == 720.f);

    const auto cw = hongguo::metricsFor(ScreenOrientationMode::PortraitClockwise);
    HONGGUO_TEST_ASSERT(cw.logical_width == 720.f && cw.logical_height == 1280.f);

    const struct {
        ScreenOrientationMode mode;
        float lx;
        float ly;
    } corners[] = {
        {ScreenOrientationMode::PortraitClockwise, 0.f, 0.f},
        {ScreenOrientationMode::PortraitClockwise, 720.f, 0.f},
        {ScreenOrientationMode::PortraitClockwise, 0.f, 1280.f},
        {ScreenOrientationMode::PortraitClockwise, 720.f, 1280.f},
        {ScreenOrientationMode::PortraitCounterClockwise, 0.f, 0.f},
        {ScreenOrientationMode::PortraitCounterClockwise, 720.f, 1280.f},
    };
    for (const auto& c : corners) {
        const auto phys = hongguo::mapLogicalPointToPhysical(c.mode, c.lx, c.ly);
        const auto back = hongguo::mapPhysicalPointToLogical(c.mode, phys.first, phys.second);
        HONGGUO_TEST_ASSERT(std::abs(back.first - c.lx) < 0.02f);
        HONGGUO_TEST_ASSERT(std::abs(back.second - c.ly) < 0.02f);
    }

    assertNavRemap(ScreenOrientationMode::PortraitClockwise, true, false, false, false, false, true, false, false);
    assertNavRemap(ScreenOrientationMode::PortraitCounterClockwise, true, false, false, false, false, false, false,
                   true);

    testCwCardinals();
    testCcwCardinals();

    const std::string path = "screen-orientation-test-temp.txt";
    hongguo::ScreenOrientationStore store;
    store.setMode(ScreenOrientationMode::PortraitCounterClockwise);
    store.saveToFile(path);
    hongguo::ScreenOrientationStore loaded;
    loaded.loadFromFile(path);
    HONGGUO_TEST_ASSERT(loaded.mode() == ScreenOrientationMode::PortraitCounterClockwise);
    std::remove(path.c_str());

    ScreenOrientationMode parsed;
    HONGGUO_TEST_ASSERT(hongguo::parseScreenOrientationMode("portrait_cw", &parsed));
    HONGGUO_TEST_ASSERT(parsed == ScreenOrientationMode::PortraitClockwise);

    float xform[6];
    hongguo::orientationNanoVgTransform(ScreenOrientationMode::PortraitClockwise, xform);
    const auto mapped = hongguo::mapLogicalPointToPhysical(ScreenOrientationMode::PortraitClockwise, 10.f, 20.f);
    HONGGUO_TEST_ASSERT(std::abs(mapped.first - 20.f) < 0.02f);
    HONGGUO_TEST_ASSERT(std::abs(mapped.second - (720.f - 10.f)) < 0.02f);

    std::cout << "screen_orientation_test: ok\n";
    return 0;
}
