#include "hongguo/log_sanitize.hpp"
#include "hongguo/native_log.hpp"
#include "hongguo/test_assert.hpp"

#include <iostream>
#include <string>

int main() {
    const std::string in =
        "Cookie: a=1; ttwid=secret2\r\n"
        "cookie: second=pair\r\n"
        "Authorization: Bearer deadbeef\r\n"
        "GET https://user:pass@hongguoduanju.com/v.mp4?token=abc#frag";
    const std::string out = hongguo::sanitizeMpvLogText(in);
    HONGGUO_TEST_ASSERT(out.find("secret2") == std::string::npos);
    HONGGUO_TEST_ASSERT(out.find("deadbeef") == std::string::npos);
    HONGGUO_TEST_ASSERT(out.find("pass@") == std::string::npos);
    HONGGUO_TEST_ASSERT(out.find("token=abc") == std::string::npos);
    HONGGUO_TEST_ASSERT(out.find("#frag") == std::string::npos);
    HONGGUO_TEST_ASSERT(out.find("<redacted>") != std::string::npos);

    const std::string red = hongguo::nativeLogRedactUrl("https://u:p@host.example/path?q=1#h");
    HONGGUO_TEST_ASSERT(red.find('?') == std::string::npos);
    HONGGUO_TEST_ASSERT(red.find('@') == std::string::npos);
    HONGGUO_TEST_ASSERT(red.find("host.example") != std::string::npos);

    std::cout << "log_sanitize_sanitizer_test: ok\n";
    return 0;
}
