#include "hgmedia_stream.hpp"

#include "hongguo/hgmedia_transport.hpp"
#include "hongguo/media_guard.hpp"
#include "hongguo/native_log.hpp"
#include "hongguo/telemetry.hpp"
#include "hongguo/url_util.hpp"

#include <curl/curl.h>
#include <mpv/stream_cb.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <unordered_map>

namespace hongguo {

namespace {

struct HgmediaSession {
    std::string url;
    std::string referer;
    std::string user_agent;
};

std::mutex g_registry_mu;
std::unordered_map<uint64_t, HgmediaSession> g_registry;
std::atomic<uint64_t> g_next_id{1};

struct CurlMediaStream {
    std::string url;
    std::string referer;
    std::string user_agent;
    std::atomic<bool> cancelled{false};
    std::mutex mu;
    CURL* curl{nullptr};
    HttpResponseHeaderAccumulator header_acc;
    HgmediaTransport transport;

    CurlMediaStream()
        : transport([this](const RangeFetchRequest& req, RangeFetchResult& out) { return curlFetch(req, out); }) {
        transport.setCancelledFlag(&cancelled);
        transport.setOutcomeLogger([](bool success, const std::string& line) {
            nativeLog(line);
            telemetryEvent(success ? TelemetryLevel::Info : TelemetryLevel::Error, "hgmedia",
                           success ? "range_ok" : "range_fail",
                           {{"detail", line.substr(0, std::min(line.size(), size_t{200}))}});
        });
    }

    ~CurlMediaStream() {
        if (curl) curl_easy_cleanup(curl);
    }

    static int xferInfo(void* userdata, curl_off_t /*dltotal*/, curl_off_t /*dlnow*/, curl_off_t /*ultotal*/,
                        curl_off_t /*ulnow*/) {
        auto* self = static_cast<CurlMediaStream*>(userdata);
        return self->cancelled.load() ? 1 : 0;
    }

    static size_t headerCb(char* buffer, size_t size, size_t nitems, void* userdata) {
        auto* self = static_cast<CurlMediaStream*>(userdata);
        const size_t total = size * nitems;
        std::string_view line(buffer, total);
        if (line.size() >= 5) {
            const std::string_view prefix = line.substr(0, 5);
            if (prefix == "HTTP/" || prefix == "http/") {
                if (self->out_body) self->out_body->clear();
                self->header_acc.reset();
            }
        }
        self->header_acc.feedLine(line);
        return total;
    }

    static size_t writeCb(char* ptr, size_t size, size_t nmemb, void* userdata) {
        auto* self = static_cast<CurlMediaStream*>(userdata);
        if (self->cancelled.load()) return 0;
        const size_t n = size * nmemb;
        if (self->out_body->size() + n > kHgmediaChunkBytes) return 0;
        self->out_body->insert(self->out_body->end(), ptr, ptr + n);
        return n;
    }

    std::vector<char>* out_body{nullptr};

    void applyCurlSecurity(CURL* c) const {
        curl_easy_setopt(c, CURLOPT_PROTOCOLS, CURLPROTO_HTTPS);
        curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS, CURLPROTO_HTTPS);
        curl_easy_setopt(c, CURLOPT_MAXREDIRS, 5L);
        curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    }

    bool ensureCurl() {
        if (curl) return true;
        curl = curl_easy_init();
        return curl != nullptr;
    }

    bool curlFetch(const RangeFetchRequest& req, RangeFetchResult& out) {
        if (cancelled.load()) {
            out.status = RangeFetchStatus::Cancelled;
            return false;
        }
        if (!ensureCurl()) {
            out.status = RangeFetchStatus::NetworkError;
            return false;
        }

        header_acc.reset();
        std::vector<char> body;
        out_body = &body;

        const std::string ca = caBundlePath();
        const std::string range = makeInclusiveRangeHeader(req.start, req.byte_count);
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_RANGE, range.c_str());
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
        curl_easy_setopt(curl, CURLOPT_CAINFO, ca.c_str());
        curl_easy_setopt(curl, CURLOPT_USERAGENT, user_agent.c_str());
        curl_easy_setopt(curl, CURLOPT_REFERER, referer.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCb);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, this);
        curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, headerCb);
        curl_easy_setopt(curl, CURLOPT_HEADERDATA, this);
        curl_easy_setopt(curl, CURLOPT_FAILONERROR, 1L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, 15000L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, 120000L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, xferInfo);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, this);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        applyCurlSecurity(curl);

        const CURLcode rc = curl_easy_perform(curl);
        out_body = nullptr;
        out.curl_code = static_cast<int>(rc);

        if (cancelled.load()) {
            out.status = RangeFetchStatus::Cancelled;
            return false;
        }
        long http = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http);
        char* effective = nullptr;
        curl_easy_getinfo(curl, CURLINFO_EFFECTIVE_URL, &effective);
        if (effective && !isPublicMediaUrl(effective)) {
            out.http_status = http;
            out.headers = header_acc.meta();
            out.body.clear();
            out.status = RangeFetchStatus::HttpError;
            return false;
        }
        out.http_status = http;
        out.headers = header_acc.meta();
        out.body = std::move(body);

        if (rc == CURLE_ABORTED_BY_CALLBACK) {
            out.status = RangeFetchStatus::Cancelled;
            return false;
        }
        if (rc != CURLE_OK) {
            out.status = RangeFetchStatus::NetworkError;
            return false;
        }
        out.status = RangeFetchStatus::Ok;
        return true;
    }

    int64_t read(char* buf, uint64_t nbytes) {
        std::lock_guard<std::mutex> lock(mu);
        return transport.read(buf, nbytes);
    }

    int64_t seek(int64_t offset) {
        std::lock_guard<std::mutex> lock(mu);
        return transport.seek(offset);
    }

    int64_t size() const {
        const int64_t t = transport.totalSize();
        if (t >= 0) return t;
        return MPV_ERROR_UNSUPPORTED;
    }

    void cancel() { cancelled.store(true); }
};

static int hgmedia_open(void* /*user_data*/, char* uri, mpv_stream_cb_info* info) {
    if (!uri || !info) return MPV_ERROR_LOADING_FAILED;
    const std::string full(uri);
    const std::string prefix = "hgmedia://";
    if (full.rfind(prefix, 0) != 0) return MPV_ERROR_LOADING_FAILED;
    uint64_t id = 0;
    try {
        id = std::stoull(full.substr(prefix.size()));
    } catch (...) {
        return MPV_ERROR_LOADING_FAILED;
    }
    HgmediaSession session;
    {
        std::lock_guard<std::mutex> lock(g_registry_mu);
        auto it = g_registry.find(id);
        if (it == g_registry.end()) return MPV_ERROR_LOADING_FAILED;
        session = it->second;
        g_registry.erase(it);
    }
    if (!isPublicMediaUrl(session.url)) return MPV_ERROR_LOADING_FAILED;
    auto* stream = new CurlMediaStream();
    stream->url = session.url;
    stream->referer = session.referer;
    stream->user_agent = session.user_agent;
    info->cookie = stream;
    info->read_fn = [](void* cookie, char* buf, uint64_t nbytes) -> int64_t {
        return static_cast<CurlMediaStream*>(cookie)->read(buf, nbytes);
    };
    info->seek_fn = [](void* cookie, int64_t offset) -> int64_t {
        const int64_t r = static_cast<CurlMediaStream*>(cookie)->seek(offset);
        return r < 0 ? MPV_ERROR_GENERIC : r;
    };
    info->size_fn = [](void* cookie) -> int64_t { return static_cast<CurlMediaStream*>(cookie)->size(); };
    info->close_fn = [](void* cookie) { delete static_cast<CurlMediaStream*>(cookie); };
    info->cancel_fn = [](void* cookie) { static_cast<CurlMediaStream*>(cookie)->cancel(); };
    return 0;
}

}  // namespace

void installHgmediaMpvProtocol(mpv_handle* mpv) {
    if (!mpv) return;
    const int rc = mpv_stream_cb_add_ro(mpv, "hgmedia", nullptr, hgmedia_open);
    if (rc < 0) {
        nativeLog("mpv: hgmedia protocol register failed code=" + std::to_string(rc));
    }
}

std::string registerHgmediaPlayUrl(const std::string& https_url, const std::string& referer,
                                   const std::string& user_agent) {
    if (https_url.rfind("https://", 0) != 0) return {};
    if (!isPublicMediaUrl(https_url)) return {};
    const uint64_t id = g_next_id.fetch_add(1);
    {
        std::lock_guard<std::mutex> lock(g_registry_mu);
        if (g_registry.size() >= kHgmediaMaxRegistryEntries) {
            g_registry.erase(g_registry.begin());
        }
        g_registry[id] = HgmediaSession{https_url, referer, user_agent};
    }
    return "hgmedia://" + std::to_string(id);
}

void parseMpvLoadfileExtra(const std::string& extra, std::string& referer, std::string& user_agent) {
    referer.clear();
    user_agent.clear();
    auto extract = [&](const char* key) {
        const std::string needle = std::string(key) + "=\"";
        const size_t p = extra.find(needle);
        if (p == std::string::npos) return std::string();
        const size_t start = p + needle.size();
        const size_t end = extra.find('"', start);
        if (end == std::string::npos) return std::string();
        return extra.substr(start, end - start);
    };
    referer = extract("referrer");
    user_agent = extract("user-agent");
}

}  // namespace hongguo
