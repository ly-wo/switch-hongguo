#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace hongguo {

constexpr size_t kHgmediaChunkBytes = 512 * 1024;
constexpr size_t kHgmediaMaxRegistryEntries = 64;

struct ContentRangeInfo {
    bool valid{false};
    int64_t start{-1};
    int64_t end{-1};
    int64_t total{-1};
};

/** Parse RFC 7233 Content-Range value (e.g. `bytes 0-511/28311552`). */
ContentRangeInfo parseContentRangeHeaderValue(std::string_view value);

struct HttpResponseMeta {
    long http_status{0};
    int64_t content_length{-1};
    ContentRangeInfo content_range;
};

/** Accumulates one HTTP response header block (resets on `HTTP/` status line). */
class HttpResponseHeaderAccumulator {
public:
    void reset();
    void feedLine(std::string_view line);
    const HttpResponseMeta& meta() const { return meta_; }

private:
    HttpResponseMeta meta_;
};

enum class RangeFetchStatus {
    Ok,
    Cancelled,
    NetworkError,
    HttpError,
    ValidationError,
};

struct RangeFetchRequest {
    int64_t start{0};
    size_t byte_count{kHgmediaChunkBytes};
};

struct RangeFetchResult {
    RangeFetchStatus status{RangeFetchStatus::NetworkError};
    long http_status{0};
    int curl_code{0};
    std::vector<char> body;
    HttpResponseMeta headers;
};

const char* rangeFetchStatusName(RangeFetchStatus status);

/** Redacted one-line summary for nativeLog (no URL/query/headers). */
std::string formatHgmediaRangeDiagnostic(const RangeFetchRequest& req, const RangeFetchResult& result,
                                         RangeFetchStatus phase);

/**
 * Validates a completed HTTP response. @p known_total is the size learned from earlier ranges (-1 if unknown).
 * On success writes the authoritative total to @p validated_total_out. Does not mutate @p known_total.
 */
RangeFetchStatus validateRangeResponse(int64_t requested_start, size_t requested_byte_count,
                                       size_t max_chunk_bytes, const RangeFetchResult& result, int64_t known_total,
                                       int64_t& validated_total_out);

std::string makeInclusiveRangeHeader(int64_t start, size_t byte_count);

using HgmediaRangeFetcher = std::function<bool(const RangeFetchRequest&, RangeFetchResult&)>;

/** Byte-range media transport with a fixed in-memory window (<= kHgmediaChunkBytes). */
class HgmediaTransport {
public:
    explicit HgmediaTransport(HgmediaRangeFetcher fetcher);

    void setCancelledFlag(std::atomic<bool>* flag) { cancelled_ = flag; }

    /** Bounded first outcome logging (nativeLog + telemetry); safe on host and device. */
    void setOutcomeLogger(std::function<void(bool success, const std::string& line)> logger) {
        outcome_logger_ = std::move(logger);
    }

    int64_t position() const { return position_; }
    int64_t totalSize() const { return total_size_; }

    /** @return bytes read, 0 at EOF, -1 on error/cancel. */
    int64_t read(char* buf, uint64_t nbytes);

    /** @return new offset on success, -1 on failure (position unchanged on failure). */
    int64_t seek(int64_t offset);

private:
    bool isCancelled() const { return cancelled_ && cancelled_->load(); }
    bool fillWindow(int64_t from);
    bool applyFetch(int64_t from, RangeFetchResult& result);

    HgmediaRangeFetcher fetcher_;
    std::atomic<bool>* cancelled_{nullptr};
    int64_t position_{0};
    int64_t total_size_{-1};
    int64_t window_base_{0};
    std::vector<char> window_;
    std::function<void(bool success, const std::string& line)> outcome_logger_;
    std::atomic<bool> logged_success_{false};
    std::atomic<bool> logged_failure_{false};

    void emitOutcome(bool success, const RangeFetchRequest& req, const RangeFetchResult& result,
                     RangeFetchStatus phase);
};

}  // namespace hongguo
