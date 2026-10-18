#pragma once

#include <atomic>
#include <cstdint>
#include <memory>

namespace hongguo::ui {

/** A queued callback can validate this token without dereferencing its former owner. */
class UiLifetime {
public:
    struct State {
        std::atomic<uint64_t> generation{1};
        std::atomic<bool> valid{true};
    };
    struct Token {
        std::shared_ptr<State> state;
        uint64_t generation{0};
    };
    using Snapshot = std::shared_ptr<const Token>;

    UiLifetime() : state_(std::make_shared<State>()) {}
    ~UiLifetime() { invalidate(); }
    UiLifetime(const UiLifetime&) = delete;
    UiLifetime& operator=(const UiLifetime&) = delete;

    Snapshot snapshot() const {
        return std::make_shared<const Token>(Token{state_, state_->generation.load(std::memory_order_acquire)});
    }

    static bool alive(const Snapshot& snap) {
        return snap && snap->state && snap->state->valid.load(std::memory_order_acquire) &&
               snap->generation == snap->state->generation.load(std::memory_order_acquire);
    }

    void invalidate() {
        state_->valid.store(false, std::memory_order_release);
        state_->generation.fetch_add(1, std::memory_order_acq_rel);
    }

private:
    std::shared_ptr<State> state_;
};

}  // namespace hongguo::ui
