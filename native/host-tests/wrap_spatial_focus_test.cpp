#include "hongguo/wrap_spatial_focus.hpp"
#include "hongguo/test_assert.hpp"

#include <iostream>
#include <vector>

namespace {

hongguo::SpatialFocusRect rect(int id, float x, float y, float w, float h) {
    return {x, y, w, h, id};
}

void testSixByFourWrap() {
    const float w = 142.f;
    const float h = 260.f;
    const float gap = 4.f;
    std::vector<hongguo::SpatialFocusRect> items;
    for (int i = 0; i < 6; ++i) {
        const int col = i % 4;
        const int row = i / 4;
        items.push_back(rect(i, col * (w + gap), row * (h + gap), w, h));
    }
    const auto current = items[0];
    HONGGUO_TEST_ASSERT(hongguo::pickSpatialFocusTarget(current, items, hongguo::SpatialFocusDirection::Down) == 4);
    HONGGUO_TEST_ASSERT(hongguo::pickSpatialFocusTarget(items[3], items, hongguo::SpatialFocusDirection::Down) == 5);
    HONGGUO_TEST_ASSERT(hongguo::pickSpatialFocusTarget(current, items, hongguo::SpatialFocusDirection::Right) == 1);
    HONGGUO_TEST_ASSERT(hongguo::pickSpatialFocusTarget(current, items, hongguo::SpatialFocusDirection::Left) == -1);
}

void testSixColumnSingleRow() {
    const float w = 142.f;
    std::vector<hongguo::SpatialFocusRect> items;
    for (int i = 0; i < 6; ++i) items.push_back(rect(i, i * (w + 4.f), 0.f, w, 260.f));
    HONGGUO_TEST_ASSERT(
        hongguo::pickSpatialFocusTarget(items[0], items, hongguo::SpatialFocusDirection::Down) == -1);
    HONGGUO_TEST_ASSERT(
        hongguo::pickSpatialFocusTarget(items[2], items, hongguo::SpatialFocusDirection::Right) == 3);
}

void testSkipsDisabledSlot() {
    const float w = 142.f;
    const float h = 260.f;
    std::vector<hongguo::SpatialFocusRect> items{
        rect(0, 0.f, 0.f, w, h),
        rect(1, w + 4.f, 0.f, w, h),
        rect(2, 0.f, h + 4.f, w, h),
    };
    // Simulate disabled/hidden by omitting id 2 from candidate list when picking from 0 down.
    std::vector<hongguo::SpatialFocusRect> enabled{items[0], items[1]};
    HONGGUO_TEST_ASSERT(
        hongguo::pickSpatialFocusTarget(items[0], enabled, hongguo::SpatialFocusDirection::Down) == -1);
    HONGGUO_TEST_ASSERT(
        hongguo::pickSpatialFocusTarget(items[0], items, hongguo::SpatialFocusDirection::Down) == 2);
}

}  // namespace

int main() {
    testSixByFourWrap();
    testSixColumnSingleRow();
    testSkipsDisabledSlot();
    std::cout << "wrap_spatial_focus_test: ok\n";
    return 0;
}
