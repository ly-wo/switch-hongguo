#include "hongguo/http_client.hpp"

#include "hongguo/media_guard.hpp"
#include "hongguo/native_log.hpp"
#include "hongguo/telemetry.hpp"
#include "hongguo/url_util.hpp"

#include <cpr/cpr.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <string_view>
#include <mutex>
#include <thread>

#ifdef __SWITCH__
#include <borealis/core/thread.hpp>
#endif

namespace hongguo {

static constexpr size_t MAX_HTML_BYTES = 10 * 1024 * 1024;
static std::string g_ca_path;

void httpConfigureCaBundle() { g_ca_path = caBundlePath(); }

static bool redirectAllowed(const std::string& url) {
    if (isHongguoSiteUrl(url)) return true;
    return isPublicMediaUrl(url);
}

struct WriteState {
    std::string body;
    size_t max{MAX_HTML_BYTES};
    bool overflow{false};
};

static bool writeCb(const std::string_view& data, intptr_t userdata) {
    auto* st = reinterpret_cast<WriteState*>(userdata);
    if (st->overflow) return false;
    if (st->body.size() + data.size() > st->max) {
        st->overflow = true;
        return false;
    }
    st->body.append(data.data(), data.size());
    return true;
}

HttpResponse fetchText(const std::string& url, int timeout_ms) {
    HttpResponse out;
    const auto started = std::chrono::steady_clock::now();
    const auto durationMs = [&started]() {
        return std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
                                  std::chrono::steady_clock::now() - started)
                                  .count());
    };
    if (!redirectAllowed(url)) {
        out.error = "host blocked";
        telemetryEvent(TelemetryLevel::Warning, "http", "request_blocked",
                       {{"route", nativeLogRedactUrl(url)}});
#ifdef DEBUG
        nativeLog("http: blocked route " + nativeLogRedactUrl(url));
#endif
        return out;
    }
    WriteState ws;
    cpr::Response r = cpr::Get(
        cpr::Url{url},
        cpr::Header{{"User-Agent",
                     "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/122.0.0.0 "
                     "Safari/537.36"},
                    {"Accept", "text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8"},
                    {"Accept-Language", "zh-CN,zh;q=0.9"}},
        cpr::VerifySsl{true},
        cpr::Ssl(cpr::ssl::CaInfo{g_ca_path}),
        cpr::Timeout{timeout_ms},
        cpr::Redirect{true},
        cpr::WriteCallback{writeCb, reinterpret_cast<intptr_t>(&ws)});
    out.status = r.status_code;
#ifdef DEBUG
    nativeLog("http: GET " + nativeLogRedactUrl(url) + " -> status=" + std::to_string(out.status) +
              " bytes=" + std::to_string(ws.body.size()));
#endif
    if (r.error) {
        out.error = r.error.message;
        telemetryEvent(TelemetryLevel::Error, "http", "request_failed",
                       {{"route", nativeLogRedactUrl(url)},
                        {"kind", "transport"},
                        {"duration_ms", durationMs()}});
#ifdef DEBUG
        nativeLog("http: curl error " + out.error);
#endif
        return out;
    }
    if (ws.overflow) {
        out.error = "response too large";
        telemetryEvent(TelemetryLevel::Error, "http", "request_failed",
                       {{"route", nativeLogRedactUrl(url)},
                        {"kind", "response_too_large"},
                        {"duration_ms", durationMs()}});
        return out;
    }
    if (!redirectAllowed(r.url.str())) {
        out.error = "redirect blocked";
        telemetryEvent(TelemetryLevel::Warning, "http", "request_failed",
                       {{"route", nativeLogRedactUrl(url)},
                        {"kind", "redirect_blocked"},
                        {"duration_ms", durationMs()}});
        return out;
    }
    if (r.status_code != 200) {
        out.error = "HTTP " + std::to_string(r.status_code);
        telemetryEvent(TelemetryLevel::Warning, "http", "request_failed",
                       {{"route", nativeLogRedactUrl(url)},
                        {"kind", "http_status"},
                        {"status", std::to_string(r.status_code)},
                        {"duration_ms", durationMs()}});
#ifdef DEBUG
        nativeLog("http: failure " + out.error);
#endif
        return out;
    }
    out.body = std::move(ws.body);
    telemetryEvent(TelemetryLevel::Info, "http", "request_ok",
                   {{"route", nativeLogRedactUrl(url)},
                    {"status", std::to_string(r.status_code)},
                    {"bytes", std::to_string(out.body.size())},
                    {"duration_ms", durationMs()}});
    return out;
}

void RequestToken::cancel() {
    if (flag_) flag_->store(false);
}

bool RequestToken::alive() const { return flag_ && flag_->load(); }

namespace {

struct Job {
    std::function<void()> work;
};

std::mutex g_mutex;
std::condition_variable g_cv;
std::deque<Job> g_jobs;
std::vector<std::thread> g_workers;
std::atomic<bool> g_running{false};
std::atomic<bool> g_shutdown{false};

static void runOnMain(const std::shared_ptr<std::atomic<bool>>& flag, std::function<void()> fn) {
    if (!fn || g_shutdown.load() || !flag->load()) return;
#ifdef __SWITCH__
    brls::Threading::sync([flag, fn]() {
        if (!g_shutdown.load() && flag->load()) fn();
    });
#else
    fn();
#endif
}

void workerLoop() {
    while (true) {
        Job job;
        {
            std::unique_lock<std::mutex> lock(g_mutex);
            g_cv.wait(lock, [] { return !g_jobs.empty() || !g_running.load(); });
            if (!g_running.load() && g_jobs.empty()) return;
            if (g_jobs.empty()) continue;
            job = std::move(g_jobs.front());
            g_jobs.pop_front();
        }
        if (g_shutdown.load()) continue;
        if (job.work) job.work();
    }
}

void ensureWorkers() {
    if (g_running.exchange(true)) return;
    for (int i = 0; i < 2; ++i) g_workers.emplace_back(workerLoop);
}

std::shared_ptr<std::atomic<bool>> makeFlag() { return std::make_shared<std::atomic<bool>>(true); }

}  // namespace

void fetchTextAsync(const std::string& url, std::shared_ptr<RequestToken> token, FetchCallback on_done,
                    int timeout_ms) {
    ensureWorkers();
    if (!token) token = std::make_shared<RequestToken>();
    if (!token->flag_) token->flag_ = makeFlag();
    auto flag = token->flag_;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_jobs.push_back(Job{[url, timeout_ms, flag, cb = std::move(on_done)]() {
            if (g_shutdown.load() || !flag->load()) return;
            HttpResponse resp = fetchText(url, timeout_ms);
            if (g_shutdown.load() || !flag->load()) return;
            runOnMain(flag, [cb = std::move(cb), resp = std::move(resp)]() mutable {
                if (cb) cb(std::move(resp));
            });
        }});
    }
    g_cv.notify_one();
}

void runAsync(std::shared_ptr<RequestToken> token, std::function<void()> work, std::function<void()> on_main) {
    ensureWorkers();
    if (!token) token = std::make_shared<RequestToken>();
    if (!token->flag_) token->flag_ = makeFlag();
    auto flag = token->flag_;
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_jobs.push_back(Job{[flag, work = std::move(work), on_main = std::move(on_main)]() {
            if (g_shutdown.load() || !flag->load()) return;
            if (work) work();
            if (!flag->load() || !on_main) return;
            runOnMain(flag, std::move(on_main));
        }});
    }
    g_cv.notify_one();
}

void shutdownHttpWorkers() {
    g_shutdown.store(true);
    if (!g_running.load()) return;
    g_running = false;
    g_cv.notify_all();
    for (auto& t : g_workers) {
        if (t.joinable()) t.join();
    }
    g_workers.clear();
    std::lock_guard<std::mutex> lock(g_mutex);
    g_jobs.clear();
}

}  // namespace hongguo
