#include "hongguo/telemetry.hpp"
#include "hongguo/test_assert.hpp"

#include <fstream>
#include <iostream>
#include <sstream>

int main() {
    const auto configured = hongguo::telemetryParseConfigText(
        "# hongguo telemetry\n enabled = true\n host = 192.168.1.23\n port = 39000\n");
    HONGGUO_TEST_ASSERT(configured.remote_enabled);
    HONGGUO_TEST_ASSERT(configured.host == "192.168.1.23");
    HONGGUO_TEST_ASSERT(configured.port == 39000);

    const auto disabled = hongguo::telemetryParseConfigText("enabled=yes\nport=70000\n");
    HONGGUO_TEST_ASSERT(!disabled.remote_enabled);
    HONGGUO_TEST_ASSERT(disabled.port == 28772);

    const auto broadcast = hongguo::telemetryParseConfigText("enabled=on\nhost=broadcast\nport=28772\n");
    HONGGUO_TEST_ASSERT(broadcast.remote_enabled);
    HONGGUO_TEST_ASSERT(broadcast.host == "broadcast");

    hongguo::telemetryInit("test-version", "host-test");
    hongguo::telemetryEvent(hongguo::TelemetryLevel::Warning, "json", "escaping",
                            {{"message", "quote=\" newline=\n slash=\\"}});
    hongguo::telemetryShutdown();
    std::ifstream telemetry("telemetry.jsonl", std::ios::binary);
    HONGGUO_TEST_ASSERT(telemetry.good());
    std::ostringstream contents;
    contents << telemetry.rdbuf();
    const std::string jsonl = contents.str();
    HONGGUO_TEST_ASSERT(jsonl.find("\"schema\":1") != std::string::npos);
    HONGGUO_TEST_ASSERT(jsonl.find("\"component\":\"json\"") != std::string::npos);
    HONGGUO_TEST_ASSERT(jsonl.find("quote=\\\"") != std::string::npos);
    HONGGUO_TEST_ASSERT(jsonl.find("newline=\\n") != std::string::npos);

    std::cout << "telemetry tests passed\n";
    return 0;
}
