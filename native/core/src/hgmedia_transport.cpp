#include "hongguo/hgmedia_transport.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstring>
#include <sstream>
#include <system_error>

namespace hongguo {

namespace {

std::string_view trimView(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
    return s;
}

bool iequals(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return true;
}

bool parseInt64(std::string_view s, int64_t& out) {
    s = trimView(s);
    if (s.empty()) return false;
    int64_t v = 0;
    const auto* begin = s.data();
    const auto* end = s.data() + s.size();
    const auto [ptr, ec] = std::from_chars(begin, end, v);
    if (ec != std::errc() || ptr != end) return false;
    out = v;
    return true;
}

bool validate206Chunk(const ContentRangeInfo& cr, int64_t requested_start, size_t requested_byte_count,
                      size_t body_len, int64_t known_total, int64_t& out_total) {
    if (!cr.valid || cr.start != requested_start) return false;
    if (cr.total < 0) return false;
    if (cr.end < cr.start) return false;
    if (cr.end >= cr.total) return false;
    if (known_total >= 0 && cr.total != known_total) return false;
    const int64_t span = cr.end - cr.start + 1;
    if (span != static_cast<int64_t>(body_len)) return false;
    if (span > static_cast<int64_t>(requested_byte_count)) return false;
    out_total = cr.total;
    return true;
}

}  // namespace

const char* rangeFetchStatusName(RangeFetchStatus status) {
    switch (status) {
        case RangeFetchStatus::Ok:
            return "ok";
        case RangeFetchStatus::Cancelled:
            return "cancelled";
        case RangeFetchStatus::NetworkError:
            return "network";
        case RangeFetchStatus::HttpError:
            return "http";
        case RangeFetchStatus::ValidationError:
            return "validation";
    }
    return "unknown";
}

std::string formatHgmediaRangeDiagnostic(const RangeFetchRequest& req, const RangeFetchResult& result,
                                         RangeFetchStatus phase) {
    std::ostringstream os;
    os << "hgmedia: range phase=" << rangeFetchStatusName(phase) << " start=" << req.start
       << " count=" << req.byte_count << " http=" << result.http_status << " curl=" << result.curl_code
       << " body=" << result.body.size() << " st=" << rangeFetchStatusName(result.status);
    if (result.headers.content_range.valid) {
        os << " cr=" << result.headers.content_range.start << "-" << result.headers.content_range.end << "/"
           << result.headers.content_range.total;
    }
    if (result.headers.content_length >= 0) os << " cl=" << result.headers.content_length;
    return os.str();
}

ContentRangeInfo parseContentRangeHeaderValue(std::string_view value) {
    ContentRangeInfo info;
    value = trimView(value);
    if (value.size() < 6 || !iequals(value.substr(0, 5), "bytes")) return info;
    value = trimView(value.substr(5));
    const size_t slash = value.find('/');
    if (slash == std::string_view::npos) return info;
    const std::string_view range_part = trimView(value.substr(0, slash));
    const std::string_view total_part = trimView(value.substr(slash + 1));
    if (iequals(total_part, "*")) return info;
    if (!parseInt64(total_part, info.total) || info.total < 0) return info;
    if (iequals(range_part, "*")) return info;
    const size_t dash = range_part.find('-');
    if (dash == std::string_view::npos) return info;
    if (!parseInt64(range_part.substr(0, dash), info.start)) return info;
    if (!parseInt64(range_part.substr(dash + 1), info.end)) return info;
    if (info.start < 0 || info.end < info.start) return info;
    info.valid = true;
    return info;
}

void HttpResponseHeaderAccumulator::reset() { meta_ = HttpResponseMeta{}; }

void HttpResponseHeaderAccumulator::feedLine(std::string_view line) {
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.remove_suffix(1);
    if (line.empty()) return;
    if (line.size() >= 5 && iequals(line.substr(0, 5), "http/")) {
        reset();
        return;
    }
    const size_t colon = line.find(':');
    if (colon == std::string_view::npos) return;
    std::string name(line.substr(0, colon));
    std::string value(line.substr(colon + 1));
    name = std::string(trimView(name));
    value = std::string(trimView(value));
    for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (name == "content-range") {
        meta_.content_range = parseContentRangeHeaderValue(value);
    } else if (name == "content-length") {
        int64_t len = -1;
        if (parseInt64(value, len) && len >= 0) meta_.content_length = len;
    }
}

RangeFetchStatus validateRangeResponse(int64_t requested_start, size_t requested_byte_count,
                                       size_t max_chunk_bytes, const RangeFetchResult& result, int64_t known_total,
                                       int64_t& validated_total_out) {
    const long http = result.http_status;
    const size_t body_len = result.body.size();
    const auto& cr = result.headers.content_range;

    if (http == 416) {
        if (known_total >= 0 && requested_start >= known_total) {
            validated_total_out = known_total;
            return RangeFetchStatus::Ok;
        }
        return RangeFetchStatus::ValidationError;
    }

    if (requested_start > 0) {
        if (http == 200) return RangeFetchStatus::ValidationError;
        if (http != 206) return RangeFetchStatus::HttpError;
        int64_t total_out = known_total;
        if (!validate206Chunk(cr, requested_start, requested_byte_count, body_len, known_total, total_out))
            return RangeFetchStatus::ValidationError;
        if (result.headers.content_length >= 0 &&
            result.headers.content_length != static_cast<int64_t>(body_len))
            return RangeFetchStatus::ValidationError;
        validated_total_out = total_out;
        return RangeFetchStatus::Ok;
    }

    if (http == 206) {
        int64_t total_out = known_total;
        if (!validate206Chunk(cr, 0, requested_byte_count, body_len, known_total, total_out))
            return RangeFetchStatus::ValidationError;
        if (body_len > max_chunk_bytes) return RangeFetchStatus::ValidationError;
        if (result.headers.content_length >= 0 &&
            result.headers.content_length != static_cast<int64_t>(body_len))
            return RangeFetchStatus::ValidationError;
        validated_total_out = total_out;
        return RangeFetchStatus::Ok;
    }

    if (http == 200) {
        if (body_len > max_chunk_bytes) return RangeFetchStatus::ValidationError;
        if (result.headers.content_length >= 0) {
            if (result.headers.content_length != static_cast<int64_t>(body_len))
                return RangeFetchStatus::ValidationError;
            validated_total_out = result.headers.content_length;
        } else {
            validated_total_out = static_cast<int64_t>(body_len);
        }
        return RangeFetchStatus::Ok;
    }

    return RangeFetchStatus::HttpError;
}

std::string makeInclusiveRangeHeader(int64_t start, size_t byte_count) {
    if (byte_count == 0) byte_count = 1;
    const int64_t end = start + static_cast<int64_t>(byte_count) - 1;
    return std::to_string(start) + "-" + std::to_string(end);
}

HgmediaTransport::HgmediaTransport(HgmediaRangeFetcher fetcher) : fetcher_(std::move(fetcher)) {}

void HgmediaTransport::emitOutcome(bool success, const RangeFetchRequest& req, const RangeFetchResult& result,
                                   RangeFetchStatus phase) {
    if (!outcome_logger_) return;
    if (success) {
        if (logged_success_.exchange(true)) return;
    } else {
        if (logged_failure_.exchange(true)) return;
    }
    outcome_logger_(success, formatHgmediaRangeDiagnostic(req, result, phase));
}

bool HgmediaTransport::applyFetch(int64_t from, RangeFetchResult& result) {
    if (isCancelled()) {
        result.status = RangeFetchStatus::Cancelled;
        emitOutcome(false, RangeFetchRequest{from, kHgmediaChunkBytes}, result, RangeFetchStatus::Cancelled);
        return false;
    }
    RangeFetchRequest req;
    req.start = from;
    req.byte_count = kHgmediaChunkBytes;
    if (total_size_ >= 0) {
        const int64_t remain = total_size_ - from;
        if (remain <= 0) {
            window_.clear();
            window_base_ = from;
            return true;
        }
        if (static_cast<int64_t>(req.byte_count) > remain)
            req.byte_count = static_cast<size_t>(remain);
    }
    if (!fetcher_(req, result)) {
        if (result.status == RangeFetchStatus::Cancelled) {
            emitOutcome(false, req, result, RangeFetchStatus::Cancelled);
            return false;
        }
        if (result.status == RangeFetchStatus::Ok) result.status = RangeFetchStatus::NetworkError;
        emitOutcome(false, req, result, result.status);
        return false;
    }
    if (isCancelled()) {
        result.status = RangeFetchStatus::Cancelled;
        emitOutcome(false, req, result, RangeFetchStatus::Cancelled);
        return false;
    }
    int64_t validated_total = total_size_;
    const RangeFetchStatus v =
        validateRangeResponse(from, req.byte_count, kHgmediaChunkBytes, result, total_size_, validated_total);
    if (v == RangeFetchStatus::Ok) {
        total_size_ = validated_total;
        window_ = std::move(result.body);
        window_base_ = from;
        emitOutcome(true, req, result, RangeFetchStatus::Ok);
        return true;
    }
    result.status = v;
    emitOutcome(false, req, result, v);
    return false;
}

bool HgmediaTransport::fillWindow(int64_t from) {
    RangeFetchResult result;
    if (!applyFetch(from, result)) return false;
    return true;
}

int64_t HgmediaTransport::read(char* buf, uint64_t nbytes) {
    if (isCancelled()) return -1;
    if (nbytes == 0) return 0;
    if (total_size_ >= 0 && position_ >= total_size_) return 0;

    uint64_t remaining = nbytes;
    uint64_t written = 0;
    while (remaining > 0) {
        if (isCancelled()) return written > 0 ? static_cast<int64_t>(written) : -1;
        if (total_size_ >= 0 && position_ >= total_size_) break;

        if (position_ < window_base_ ||
            position_ >= window_base_ + static_cast<int64_t>(window_.size())) {
            if (!fillWindow(position_)) {
                return written > 0 ? static_cast<int64_t>(written) : -1;
            }
            if (window_.empty()) {
                if (total_size_ >= 0 && position_ >= total_size_) break;
                return written > 0 ? static_cast<int64_t>(written) : 0;
            }
        }

        const size_t idx = static_cast<size_t>(position_ - window_base_);
        const size_t avail = window_.size() - idx;
        const size_t take =
            static_cast<size_t>(remaining) < avail ? static_cast<size_t>(remaining) : avail;
        std::memcpy(buf + written, window_.data() + idx, take);
        position_ += static_cast<int64_t>(take);
        written += take;
        remaining -= take;
        if (total_size_ >= 0 && position_ >= total_size_) break;
    }
    return static_cast<int64_t>(written);
}

int64_t HgmediaTransport::seek(int64_t offset) {
    if (isCancelled()) return -1;
    if (offset < 0) return -1;
    if (total_size_ >= 0 && offset > total_size_) return -1;

    const int64_t saved_position = position_;
    const int64_t saved_base = window_base_;
    const int64_t saved_total = total_size_;
    const std::vector<char> saved_window = window_;

    if (total_size_ >= 0 && offset == total_size_) {
        position_ = offset;
        window_.clear();
        window_base_ = offset;
        return offset;
    }

    position_ = offset;
    window_.clear();
    window_base_ = offset;
    if (!fillWindow(offset)) {
        position_ = saved_position;
        window_base_ = saved_base;
        window_ = saved_window;
        total_size_ = saved_total;
        return -1;
    }
    return offset;
}

}  // namespace hongguo
