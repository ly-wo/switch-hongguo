#pragma once

#include <cstdint>

namespace hongguo {

class PlayerPlaybackState {
public:
    enum class Phase { Idle, Resolving, Loading, Loaded, Error, Stopped };
    enum class StopKind { UserOrSwitch, NaturalEofTransport };

    uint64_t beginResolve() {
        ++generation_;
        phase_ = Phase::Resolving;
        duration_ = 0;
        eof_pending_ = false;
        return generation_;
    }

    void onStartFile(uint64_t generation) {
        if (generation != generation_) return;
        phase_ = Phase::Loading;
        duration_ = 0;
        eof_pending_ = false;
    }

    void onLoaded(uint64_t generation) {
        if (generation != generation_ || phase_ != Phase::Loading) return;
        phase_ = Phase::Loaded;
    }

    bool acceptTick(uint64_t generation, int64_t position, int64_t duration) {
        if (generation != generation_ || phase_ != Phase::Loaded || position < 0 || duration <= 0) return false;
        duration_ = duration;
        return true;
    }

    void onError(uint64_t generation) {
        if (generation != generation_) return;
        phase_ = Phase::Error;
        duration_ = 0;
        eof_pending_ = false;
    }

    void onStop(uint64_t generation, StopKind kind = StopKind::UserOrSwitch) {
        if (generation != generation_) return;
        phase_ = Phase::Stopped;
        duration_ = 0;
        eof_pending_ = false;
    }

    bool queueNaturalEof(uint64_t generation) {
        if (generation != generation_ || phase_ != Phase::Loaded || eof_pending_) return false;
        eof_pending_ = true;
        return true;
    }

    void cancelNaturalEof(uint64_t generation) {
        if (generation != generation_) return;
        eof_pending_ = false;
    }

    bool consumeNaturalEof(uint64_t generation) {
        if (generation != generation_ || !eof_pending_) return false;
        eof_pending_ = false;
        return true;
    }

    uint64_t generation() const { return generation_; }
    Phase phase() const { return phase_; }
    bool naturalEofPending() const { return eof_pending_; }
    bool durationKnown() const { return phase_ == Phase::Loaded && duration_ > 0; }
    int64_t durationSeconds() const { return duration_; }

private:
    uint64_t generation_{0};
    int64_t duration_{0};
    Phase phase_{Phase::Idle};
    bool eof_pending_{false};
};

}  // namespace hongguo
