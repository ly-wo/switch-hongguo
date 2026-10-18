#include "media_protocol_log.hpp"

#include "hongguo/native_log.hpp"
#include "hongguo/telemetry.hpp"

extern "C" {
#include <libavformat/avformat.h>
}

#include <cstring>
#include <string>
#include <vector>

namespace hongguo {

void logMediaProtocolCapabilities() {
    std::vector<std::string> input;
    void* opaque = nullptr;
    const char* name = nullptr;
    while ((name = avio_enum_protocols(&opaque, 0)) != nullptr) {
        input.emplace_back(name);
    }
    bool has_http = false;
    bool has_https = false;
    bool has_tls = false;
    for (const auto& p : input) {
        if (p == "http") has_http = true;
        if (p == "https") has_https = true;
        if (p == "tls") has_tls = true;
    }
    const std::string msg = "mpv: ffmpeg_input_protocols http=" + std::string(has_http ? "yes" : "no") +
                            " https=" + std::string(has_https ? "yes" : "no") + " tls=" +
                            std::string(has_tls ? "yes" : "no") + " hgmedia=curl_bridge";
    nativeLog(msg);
    telemetryEvent(TelemetryLevel::Info, "mpv", "protocol_caps",
                   {{"http", has_http ? "yes" : "no"},
                    {"https", has_https ? "yes" : "no"},
                    {"tls", has_tls ? "yes" : "no"},
                    {"hgmedia", "curl"}});
}

}  // namespace hongguo
