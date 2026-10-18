#pragma once

#include <cstdint>

namespace hongguo {

/**
 * Serial ownership for the process-global MPV instance. A deferred destructor
 * may release only its own token and therefore cannot stop a newer player.
 * Access is confined to the Borealis/UI thread.
 */
class PlayerOwnerState {
public:
    uint64_t acquire() {
        current_ = ++sequence_;
        return current_;
    }

    bool owns(uint64_t token) const { return token != 0 && token == current_; }

    bool release(uint64_t token) {
        if (!owns(token)) return false;
        current_ = 0;
        return true;
    }

private:
    uint64_t sequence_{0};
    uint64_t current_{0};
};

}  // namespace hongguo
