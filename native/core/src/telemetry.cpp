#include "hongguo/telemetry.hpp"

#include "hongguo/native_log.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>

#ifdef __SWITCH__
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace hongguo {
namespace {

constexpr size_t kMaxLogBytes = 512 * 1024;
constexpr auto kHeartbeatInterval = std::chrono::seconds(30);

std::mutex g_mutex;
TelemetryConfig g_config;
std::string g_log_path;
std::string g_previous_path;
std::string g_state_path;
std::string g_session;
std::string g_app_version;
std::string g_build_type;
uint64_t g_sequence = 0;
bool g_initialized = false;
std::chrono::steady_clock::time_point g_started;
std::chrono::steady_clock::time_point g_last_heartbeat;
#ifdef __SWITCH__
int g_udp_socket = -1;
sockaddr_in g_udp_target{};
#endif

std::string trim(std::string value) {
    auto not_space = [](unsigned char ch) { return !std::isspace(ch); };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

bool parseEnabled(const std::string& value) {
    const std::string normalized = lower(trim(value));
    return normalized == "1" || normalized == "true" || normalized == "yes" || normalized == "on";
}

std::string jsonEscape(const std::string& value, size_t max_length = 256) {
    std::ostringstream out;
    size_t consumed = 0;
    for (unsigned char ch : value) {
        if (consumed++ >= max_length) {
            out << "...";
            break;
        }
        switch (ch) {
            case '\\': out << "\\\\"; break;
            case '"': out << "\\\""; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (ch < 0x20) {
                    out << "\\u" << std::hex << std::setw(4) << std::setfill('0') << static_cast<int>(ch)
                        << std::dec;
                } else {
                    out << static_cast<char>(ch);
                }
        }
    }
    return out.str();
}

const char* levelName(TelemetryLevel level) {
    switch (level) {
        case TelemetryLevel::Debug: return "debug";
        case TelemetryLevel::Info: return "info";
        case TelemetryLevel::Warning: return "warning";
        case TelemetryLevel::Error: return "error";
    }
    return "info";
}

std::string utcTimestamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t raw = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &raw);
#else
    gmtime_r(&raw, &tm);
#endif
    std::ostringstream out;
    out << std::put_time(&tm, "%Y-%m-%dT%H:%M:%SZ");
    return out.str();
}

uint64_t uptimeMs() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - g_started).count());
}

std::string makeSessionId() {
    const auto wall = std::chrono::system_clock::now().time_since_epoch().count();
    const auto steady = std::chrono::steady_clock::now().time_since_epoch().count();
    std::ostringstream out;
    out << std::hex << wall << '-' << (steady & 0xfffff);
    return out.str();
}

#ifdef __SWITCH__
const char* skipSdmcPrefix(const char* path) {
    if (path && std::strncmp(path, "sdmc:", 5) == 0) return path + 5;
    return path;
}

void ensureParentDirs(const char* file_path) {
    const char* relative = skipSdmcPrefix(file_path);
    if (!relative || !*relative) return;
    char path[512];
    std::snprintf(path, sizeof(path), "%s", relative);
    char* last_slash = std::strrchr(path, '/');
    if (!last_slash) return;
    *last_slash = '\0';
    for (char* cursor = path + 1; *cursor; ++cursor) {
        if (*cursor != '/') continue;
        *cursor = '\0';
        mkdir(path, 0777);
        *cursor = '/';
    }
    mkdir(path, 0777);
}
#else
void ensureParentDirs(const char*) {}
#endif

std::string readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
}

void rotateIfNeeded() {
    std::ifstream in(g_log_path, std::ios::binary | std::ios::ate);
    if (!in || in.tellg() < static_cast<std::streamoff>(kMaxLogBytes)) return;
    in.close();
    std::remove(g_previous_path.c_str());
    std::rename(g_log_path.c_str(), g_previous_path.c_str());
}

void writeState(bool clean) {
    std::ofstream out(g_state_path, std::ios::trunc);
    if (!out) return;
    out << "session=" << g_session << '\n' << "clean=" << (clean ? "1" : "0") << '\n';
}

bool previousRunWasUnclean(const std::string& state) {
    if (state.empty()) return false;
    std::istringstream lines(state);
    std::string line;
    while (std::getline(lines, line)) {
        if (trim(line) == "clean=1") return false;
    }
    return state.find("session=") != std::string::npos;
}

#ifdef __SWITCH__
bool configureUdp() {
    if (!g_config.remote_enabled || g_config.host.empty()) return false;
    g_udp_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (g_udp_socket < 0) return false;
    fcntl(g_udp_socket, F_SETFL, fcntl(g_udp_socket, F_GETFL, 0) | O_NONBLOCK);
    g_udp_target = {};
    g_udp_target.sin_family = AF_INET;
    g_udp_target.sin_port = htons(g_config.port);
    if (lower(g_config.host) == "broadcast") {
        int enabled = 1;
        setsockopt(g_udp_socket, SOL_SOCKET, SO_BROADCAST, &enabled, sizeof(enabled));
        g_udp_target.sin_addr.s_addr = htonl(INADDR_BROADCAST);
        return true;
    }
    if (inet_pton(AF_INET, g_config.host.c_str(), &g_udp_target.sin_addr) == 1) return true;
    close(g_udp_socket);
    g_udp_socket = -1;
    return false;
}

void sendRemote(const std::string& line) {
    if (g_udp_socket < 0) return;
    sendto(g_udp_socket, line.data(), line.size(), MSG_DONTWAIT, reinterpret_cast<sockaddr*>(&g_udp_target),
           sizeof(g_udp_target));
}
#else
bool configureUdp() { return false; }
void sendRemote(const std::string&) {}
#endif

std::string buildEvent(TelemetryLevel level, const std::string& component, const std::string& event,
                       TelemetryFields fields) {
    std::ostringstream out;
    out << "{\"schema\":1,\"ts\":\"" << utcTimestamp() << "\",\"uptime_ms\":" << uptimeMs()
        << ",\"seq\":" << ++g_sequence << ",\"session\":\"" << jsonEscape(g_session, 80)
        << "\",\"version\":\"" << jsonEscape(g_app_version, 32) << "\",\"build\":\""
        << jsonEscape(g_build_type, 16) << "\",\"level\":\"" << levelName(level) << "\",\"component\":\""
        << jsonEscape(component, 48) << "\",\"event\":\"" << jsonEscape(event, 64) << '"';
    if (fields.size() > 0) {
        out << ",\"fields\":{";
        bool first = true;
        size_t field_count = 0;
        for (const auto& field : fields) {
            if (field_count++ >= 12) break;
            if (!first) out << ',';
            first = false;
            out << '"' << jsonEscape(field.first, 48) << "\":\"" << jsonEscape(field.second) << '"';
        }
        out << '}';
    }
    out << '}';
    return out.str();
}

void emitLocked(TelemetryLevel level, const std::string& component, const std::string& event,
                TelemetryFields fields) {
    rotateIfNeeded();
    const std::string line = buildEvent(level, component, event, fields);
    std::ofstream out(g_log_path, std::ios::app | std::ios::binary);
    if (out) out << line << '\n';
    sendRemote(line);
#ifdef DEBUG
    if (component != "telemetry" || (event != "session_start" && event != "session_end")) {
        nativeLog(std::string("telemetry: ") + line);
    }
#endif
}

}  // namespace

TelemetryConfig telemetryParseConfigText(const std::string& text) {
    TelemetryConfig config;
    std::istringstream lines(text);
    std::string line;
    while (std::getline(lines, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;
        const size_t separator = line.find('=');
        if (separator == std::string::npos) continue;
        const std::string key = lower(trim(line.substr(0, separator)));
        const std::string value = trim(line.substr(separator + 1));
        if (key == "enabled") {
            config.remote_enabled = parseEnabled(value);
        } else if (key == "host") {
            config.host = value;
        } else if (key == "port") {
            try {
                const unsigned long parsed = std::stoul(value);
                if (parsed > 0 && parsed <= 65535) config.port = static_cast<uint16_t>(parsed);
            } catch (...) {
            }
        }
    }
    if (config.host.empty()) config.remote_enabled = false;
    return config;
}

void telemetryInit(const std::string& app_version, const std::string& build_type) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_initialized) return;
#ifdef __SWITCH__
    const std::string base = "sdmc:/switch/.hongguo-native/";
#else
    const std::string base;
#endif
    g_log_path = base + "telemetry.jsonl";
    g_previous_path = base + "telemetry.previous.jsonl";
    g_state_path = base + "telemetry.state";
    ensureParentDirs(g_log_path.c_str());
    const bool unclean = previousRunWasUnclean(readFile(g_state_path));
    g_config = telemetryParseConfigText(readFile(base + "telemetry.ini"));
    g_session = makeSessionId();
    g_app_version = app_version;
    g_build_type = build_type;
    g_sequence = 0;
    g_started = std::chrono::steady_clock::now();
    g_last_heartbeat = g_started;
    rotateIfNeeded();
    writeState(false);
    const bool remote_ready = configureUdp();
    g_initialized = true;
    emitLocked(TelemetryLevel::Info, "telemetry", "session_start",
               {{"remote", remote_ready ? "ready" : (g_config.remote_enabled ? "invalid" : "disabled")},
                {"target", g_config.remote_enabled ? g_config.host + ":" + std::to_string(g_config.port) : "local"},
                {"previous_run", unclean ? "unclean" : "clean_or_first"}});
}

void telemetryEvent(TelemetryLevel level, const std::string& component, const std::string& event,
                    TelemetryFields fields) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_initialized) return;
    emitLocked(level, component, event, fields);
}

void telemetryHeartbeat() {
    const auto now = std::chrono::steady_clock::now();
    if (now - g_last_heartbeat < kHeartbeatInterval) return;
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_initialized || now - g_last_heartbeat < kHeartbeatInterval) return;
    g_last_heartbeat = now;
    emitLocked(TelemetryLevel::Debug, "app", "heartbeat", {});
}

void telemetryShutdown() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_initialized) return;
    emitLocked(TelemetryLevel::Info, "telemetry", "session_end", {{"clean", "true"}});
    writeState(true);
#ifdef __SWITCH__
    if (g_udp_socket >= 0) close(g_udp_socket);
    g_udp_socket = -1;
#endif
    g_initialized = false;
}

}  // namespace hongguo
