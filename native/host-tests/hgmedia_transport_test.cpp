#include "hongguo/hgmedia_transport.hpp"
#include "hongguo/test_assert.hpp"

#include <atomic>
#include <iostream>
#include <string>
#include <vector>

namespace {

constexpr int64_t kTotal27M = 27 * 1024 * 1024;

hongguo::RangeFetchResult make206(int64_t start, size_t len, int64_t total) {
    hongguo::RangeFetchResult r;
    r.status = hongguo::RangeFetchStatus::Ok;
    r.http_status = 206;
    r.body.assign(len, static_cast<char>(start & 0xff));
    r.headers.content_range.valid = true;
    r.headers.content_range.start = start;
    r.headers.content_range.end = start + static_cast<int64_t>(len) - 1;
    r.headers.content_range.total = total;
    r.headers.content_length = static_cast<int64_t>(len);
    return r;
}

}  // namespace

int main() {
    int64_t validated = -1;
    {
        const auto cr = hongguo::parseContentRangeHeaderValue("bytes 0-524287/28311552");
        HONGGUO_TEST_ASSERT(cr.valid);
        HONGGUO_TEST_ASSERT(cr.start == 0);
        HONGGUO_TEST_ASSERT(cr.end == 524287);
        HONGGUO_TEST_ASSERT(cr.total == 28311552);
        HONGGUO_TEST_ASSERT(!hongguo::parseContentRangeHeaderValue("bytes */28311552").valid);
    }
    {
        hongguo::RangeFetchResult res = make206(0, hongguo::kHgmediaChunkBytes, kTotal27M);
        const auto st = hongguo::validateRangeResponse(0, hongguo::kHgmediaChunkBytes, hongguo::kHgmediaChunkBytes,
                                                       res, -1, validated);
        HONGGUO_TEST_ASSERT(st == hongguo::RangeFetchStatus::Ok);
        HONGGUO_TEST_ASSERT(validated == kTotal27M);
    }
    {
        hongguo::RangeFetchResult res = make206(0, hongguo::kHgmediaChunkBytes, kTotal27M);
        res.headers.content_length = static_cast<int64_t>(hongguo::kHgmediaChunkBytes);
        validated = -1;
        const auto st = hongguo::validateRangeResponse(0, hongguo::kHgmediaChunkBytes, hongguo::kHgmediaChunkBytes,
                                                       res, -1, validated);
        HONGGUO_TEST_ASSERT(st == hongguo::RangeFetchStatus::Ok);
        HONGGUO_TEST_ASSERT(validated == kTotal27M);
    }
    {
        hongguo::RangeFetchResult bad = make206(0, 100, 500);
        bad.headers.content_range.end = 499;
        validated = -1;
        HONGGUO_TEST_ASSERT(hongguo::validateRangeResponse(0, 100, hongguo::kHgmediaChunkBytes, bad, -1, validated) ==
                            hongguo::RangeFetchStatus::ValidationError);
        HONGGUO_TEST_ASSERT(validated == -1);
    }
    {
        hongguo::RangeFetchResult bad = make206(0, 100, 500);
        bad.headers.content_length = 99;
        validated = 500;
        HONGGUO_TEST_ASSERT(hongguo::validateRangeResponse(0, 100, hongguo::kHgmediaChunkBytes, bad, 500, validated) ==
                            hongguo::RangeFetchStatus::ValidationError);
        HONGGUO_TEST_ASSERT(validated == 500);
    }
    {
        hongguo::RangeFetchResult bad = make206(0, hongguo::kHgmediaChunkBytes + 1, kTotal27M);
        validated = -1;
        HONGGUO_TEST_ASSERT(hongguo::validateRangeResponse(0, hongguo::kHgmediaChunkBytes, hongguo::kHgmediaChunkBytes,
                                                           bad, -1, validated) ==
                            hongguo::RangeFetchStatus::ValidationError);
    }

    std::atomic<bool> cancelled{false};
    int fetch_count = 0;
    hongguo::HgmediaTransport transport([&](const hongguo::RangeFetchRequest& req, hongguo::RangeFetchResult& out) {
        ++fetch_count;
        if (req.start == 0) {
            out = make206(0, hongguo::kHgmediaChunkBytes, kTotal27M);
            return true;
        }
        if (req.start == static_cast<int64_t>(hongguo::kHgmediaChunkBytes)) {
            out = make206(req.start, hongguo::kHgmediaChunkBytes, kTotal27M);
            return true;
        }
        out.status = hongguo::RangeFetchStatus::HttpError;
        return false;
    });
    transport.setCancelledFlag(&cancelled);

    char buf[4096];
    const int64_t n = transport.read(buf, sizeof(buf));
    HONGGUO_TEST_ASSERT(n == static_cast<int64_t>(sizeof(buf)));
    HONGGUO_TEST_ASSERT(transport.totalSize() == kTotal27M);

    transport.seek(static_cast<int64_t>(hongguo::kHgmediaChunkBytes) - 16);
    const int64_t cross = transport.read(buf, 32);
    HONGGUO_TEST_ASSERT(cross == 32);
    HONGGUO_TEST_ASSERT(fetch_count >= 2);

    const int64_t pos = transport.seek(static_cast<int64_t>(hongguo::kHgmediaChunkBytes));
    HONGGUO_TEST_ASSERT(pos == static_cast<int64_t>(hongguo::kHgmediaChunkBytes));

    constexpr int64_t kTailTotal = static_cast<int64_t>(hongguo::kHgmediaChunkBytes) + 123;
    hongguo::HgmediaTransport tail([&](const hongguo::RangeFetchRequest& req, hongguo::RangeFetchResult& out) {
        if (req.start == 0) {
            out = make206(0, hongguo::kHgmediaChunkBytes, kTailTotal);
            return true;
        }
        if (req.start == static_cast<int64_t>(hongguo::kHgmediaChunkBytes)) {
            out = make206(req.start, 123, kTailTotal);
            return true;
        }
        return false;
    });
    HONGGUO_TEST_ASSERT(tail.read(buf, 8) == 8);
    tail.seek(static_cast<int64_t>(hongguo::kHgmediaChunkBytes));
    HONGGUO_TEST_ASSERT(tail.read(buf, 200) == 123);
    HONGGUO_TEST_ASSERT(tail.totalSize() == kTailTotal);

    hongguo::HgmediaTransport reject200([&](const hongguo::RangeFetchRequest& req, hongguo::RangeFetchResult& out) {
        if (req.start > 0) {
            out.status = hongguo::RangeFetchStatus::Ok;
            out.http_status = 200;
            out.body.assign(64, 'x');
            out.headers = {};
            return true;
        }
        out = make206(0, 128, 1024);
        return true;
    });
    HONGGUO_TEST_ASSERT(reject200.read(buf, 16) == 16);
    const int64_t before = reject200.position();
    const int64_t size_before = reject200.totalSize();
    HONGGUO_TEST_ASSERT(reject200.seek(512) < 0);
    HONGGUO_TEST_ASSERT(reject200.position() == before);
    HONGGUO_TEST_ASSERT(reject200.totalSize() == size_before);

    hongguo::HgmediaTransport eof_transport([&](const hongguo::RangeFetchRequest& req, hongguo::RangeFetchResult& out) {
        if (req.start == 0) {
            out.status = hongguo::RangeFetchStatus::Ok;
            out.http_status = 200;
            out.body.assign(8, 'a');
            out.headers.content_length = 8;
            return true;
        }
        return false;
    });
    HONGGUO_TEST_ASSERT(eof_transport.read(buf, 8) == 8);
    HONGGUO_TEST_ASSERT(eof_transport.totalSize() == 8);
    HONGGUO_TEST_ASSERT(eof_transport.seek(8) == 8);
    HONGGUO_TEST_ASSERT(eof_transport.read(buf, 4) == 0);

    std::atomic<bool> cancel_flag{false};
    std::atomic<bool> cancel_during{false};
    hongguo::HgmediaTransport cancel_t([&](const hongguo::RangeFetchRequest&, hongguo::RangeFetchResult& out) {
        if (cancel_during.load()) {
            out.status = hongguo::RangeFetchStatus::Cancelled;
            return false;
        }
        out = make206(0, 64, 1024);
        return true;
    });
    cancel_t.setCancelledFlag(&cancel_flag);
    HONGGUO_TEST_ASSERT(cancel_t.read(buf, 8) == 8);
    cancel_during.store(true);
    cancel_flag.store(true);
    HONGGUO_TEST_ASSERT(cancel_t.seek(512) < 0);

    std::cout << "hgmedia_transport_test: ok (mock fetcher only; not real curl/hardware)\n";
    return 0;
}
