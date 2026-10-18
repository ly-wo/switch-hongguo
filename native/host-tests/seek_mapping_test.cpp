#include "hongguo/seek_mapping.hpp"
#include "hongguo/test_assert.hpp"

#include <cmath>
#include <iostream>

int main() {
    HONGGUO_TEST_ASSERT(std::abs(hongguo::seekProgressFromGlobalX(50.f, 10.f, 200.f, 36.f) - (22.f / 164.f)) < 0.01f);
    HONGGUO_TEST_ASSERT(hongguo::seekSecondsFromProgress(0.5f, 120) == 60);
    HONGGUO_TEST_ASSERT(hongguo::seekProgressFromSeconds(30, 120) == 0.25f);
    const float step = hongguo::seekControllerStepProgress(600, 5);
    HONGGUO_TEST_ASSERT(step > 0.008f && step < 0.009f);
    const float live = 0.4f;
    const float preview = hongguo::seekProgressFromGlobalX(120.f, 10.f, 200.f, 36.f);
    HONGGUO_TEST_ASSERT(preview > live);
    HONGGUO_TEST_ASSERT(hongguo::seekProgressFromPanDelta(live, 0.f, 200.f, 36.f) == live);
    std::cout << "seek_mapping_test: ok\n";
    return 0;
}
