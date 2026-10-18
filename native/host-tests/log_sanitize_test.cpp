#include "hongguo/log_sanitize.hpp"
#include "hongguo/test_assert.hpp"

#include <iostream>
#include <string>

int main() {
    const std::string in =
        "Opening https://hongguoduanju.com/video/public/123/360p.mp4?token=secret&x=1 Cookie: ttwid=abc; "
        "Authorization: Bearer deadbeef";
    const std::string out = hongguo::sanitizeMpvLogText(in);
    HONGGUO_TEST_ASSERT(out.find("secret") == std::string::npos);
    HONGGUO_TEST_ASSERT(out.find("deadbeef") == std::string::npos);
    HONGGUO_TEST_ASSERT(out.find("ttwid=abc") == std::string::npos);
    HONGGUO_TEST_ASSERT(out.find("hongguoduanju.com") != std::string::npos);
    HONGGUO_TEST_ASSERT(out.find("<redacted>") != std::string::npos);
    std::cout << "log_sanitize_test: ok\n";
    return 0;
}
