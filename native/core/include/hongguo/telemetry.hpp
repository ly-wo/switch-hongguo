#pragma once

#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>

namespace hongguo {

enum class TelemetryLevel { Debug, Info, Warning, Error };

struct TelemetryConfig {
    bool remote_enabled{false};
    std::string host;
    uint16_t port{28772};
};

using TelemetryFields = std::initializer_list<std::pair<std::string, std::string>>;

TelemetryConfig telemetryParseConfigText(const std::string& text);
void telemetryInit(const std::string& app_version, const std::string& build_type);
void telemetryEvent(TelemetryLevel level, const std::string& component, const std::string& event,
                    TelemetryFields fields = {});
void telemetryHeartbeat();
void telemetryShutdown();

}  // namespace hongguo
