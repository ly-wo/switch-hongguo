#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <string>

namespace hongguo {

struct HttpResponse {
    long status{0};
    std::string body;
    std::string error;
};

class RequestToken {
public:
    RequestToken() : flag_(std::make_shared<std::atomic<bool>>(true)) {}
    void cancel();
    bool alive() const;

    std::shared_ptr<std::atomic<bool>> flag_;
};

using FetchCallback = std::function<void(HttpResponse)>;

void httpConfigureCaBundle();
HttpResponse fetchText(const std::string& url, int timeout_ms = 30000);

void fetchTextAsync(const std::string& url, std::shared_ptr<RequestToken> token, FetchCallback on_done,
                    int timeout_ms = 30000);

/** Run work on HTTP worker pool, then marshal to Borealis main thread if token still alive. */
void runAsync(std::shared_ptr<RequestToken> token, std::function<void()> work,
              std::function<void()> on_main);

void shutdownHttpWorkers();

}  // namespace hongguo
