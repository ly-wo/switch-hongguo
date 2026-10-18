#include "hongguo/native_log.hpp"

#include <chrono>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <mutex>
#include <sstream>

#ifdef __SWITCH__
#include <switch.h>
#include <cstring>
#include <sys/stat.h>
#endif

namespace hongguo {

static std::mutex g_log_mu;
static std::string g_log_path;
static bool g_log_path_alt = false;
static constexpr size_t kMaxLogBytes = 256 * 1024;

#ifdef __SWITCH__
static const char* skipSdmcPrefix(const char* path) {
    if (path && strncmp(path, "sdmc:", 5) == 0) return path + 5;
    return path;
}

static void ensureLogParentDirs(const char* file_path) {
    const char* rel = skipSdmcPrefix(file_path);
    if (!rel || !*rel) return;

    char path[512];
    std::snprintf(path, sizeof(path), "%s", rel);
    char* last_slash = nullptr;
    for (char* p = path; *p; ++p) {
        if (*p == '/') last_slash = p;
    }
    if (!last_slash) return;
    *last_slash = '\0';
    if (!path[0]) return;

    for (char* p = path + 1; *p; ++p) {
        if (*p == '/') {
            *p = '\0';
            mkdir(path, 0777);
            *p = '/';
        }
    }
    mkdir(path, 0777);
}

static std::string pickLogFilePath() {
    const std::string primary = "sdmc:/switch/.hongguo-native/native.log";
    struct stat st {};
    if (stat(primary.c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
        return "sdmc:/switch/.hongguo-native/native-run.log";
    }
    return primary;
}
#endif

void nativeLogInit() {
#ifdef __SWITCH__
    g_log_path = pickLogFilePath();
    g_log_path_alt = (g_log_path.find("native-run.log") != std::string::npos);
    ensureLogParentDirs(g_log_path.c_str());
#else
    g_log_path = "native.log";
#endif
}

std::string nativeLogRedactUrl(const std::string& url) {
    if (url.empty()) return "(empty)";
    std::string work = url;
    const size_t hash = work.find('#');
    if (hash != std::string::npos) work.resize(hash);
    size_t scheme = work.find("://");
    size_t host_start = scheme == std::string::npos ? 0 : scheme + 3;
    const size_t at = work.find('@', host_start);
    if (at != std::string::npos && (scheme == std::string::npos || at < work.find('/', host_start))) {
        host_start = at + 1;
    }
    size_t path_start = work.find('/', host_start);
    std::string host =
        path_start == std::string::npos ? work.substr(host_start) : work.substr(host_start, path_start - host_start);
    if (path_start == std::string::npos) return host;
    std::string path = work.substr(path_start);
    const size_t q = path.find('?');
    if (q != std::string::npos) path.resize(q);
    if (path.size() > 48) path = path.substr(0, 48) + "...";
    return host + path;
}

static void mirrorToStdout(const std::string& line) {
#ifdef DEBUG
    std::fputs(line.c_str(), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout);
#endif
}

void nativeLog(const std::string& line) {
    std::lock_guard<std::mutex> lock(g_log_mu);
    if (g_log_path.empty()) nativeLogInit();
    mirrorToStdout(line);
    std::ofstream out(g_log_path, std::ios::app);
    if (!out) return;
    if (g_log_path_alt) {
        out << "# note: native.log is a directory on SD; using native-run.log\n";
        g_log_path_alt = false;
    }
    const auto now = std::chrono::system_clock::now();
    const auto t = std::chrono::system_clock::to_time_t(now);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    out << std::put_time(&tm, "%F %T") << " " << line << '\n';
    out.close();
#ifdef __SWITCH__
    std::ifstream in(g_log_path, std::ios::ate | std::ios::binary);
    if (in && (size_t)in.tellg() > kMaxLogBytes) {
        in.close();
        std::ifstream full(g_log_path, std::ios::binary);
        std::string data((std::istreambuf_iterator<char>(full)), {});
        if (data.size() > kMaxLogBytes / 2) data.erase(0, data.size() - kMaxLogBytes / 2);
        std::ofstream trunc(g_log_path, std::ios::trunc | std::ios::binary);
        trunc << data;
    }
#endif
}

}  // namespace hongguo
