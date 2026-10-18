#pragma once

#include <cstdint>

namespace hongguo {

enum class NaturalEofSource { None, EofReachedProperty, EndFile };

struct NaturalEofEmit {
    bool should_emit{false};
    NaturalEofSource source{NaturalEofSource::None};
};

/** Exactly-once natural completion signal for keep-open=yes (eof-reached + END_FILE fallback). */
class PlayerNaturalEofGate {
public:
    void onStartFile(uint64_t generation) {
        generation_ = generation;
        loaded_ = false;
        stopped_ = false;
        error_ = false;
        signaled_ = false;
        eof_reached_ = false;
    }

    void onFileLoaded(uint64_t generation) {
        if (generation != generation_) return;
        loaded_ = true;
    }

    void onPlaybackStopped(uint64_t generation) {
        if (generation != generation_) return;
        stopped_ = true;
    }

    void onFileError(uint64_t generation) {
        if (generation != generation_) return;
        error_ = true;
        stopped_ = true;
    }

    NaturalEofEmit onEofReachedChanged(uint64_t generation, bool eof_reached) {
        if (generation != generation_ || stopped_ || error_) return {};
        if (!loaded_) return {};
        if (!eof_reached) {
            if (signaled_) signaled_ = false;
            eof_reached_ = false;
            return {};
        }
        if (signaled_ || eof_reached_) return {};
        eof_reached_ = true;
        signaled_ = true;
        return {true, NaturalEofSource::EofReachedProperty};
    }

    NaturalEofEmit onEndFileEof(uint64_t generation) {
        if (generation != generation_ || stopped_ || error_) return {};
        if (signaled_) return {};
        if (!loaded_) return {};
        signaled_ = true;
        return {true, NaturalEofSource::EndFile};
    }

    bool signaled() const { return signaled_; }
    uint64_t generation() const { return generation_; }

private:
    uint64_t generation_{0};
    bool loaded_{false};
    bool stopped_{false};
    bool error_{false};
    bool signaled_{false};
    bool eof_reached_{false};
};

inline const char* naturalEofSourceName(NaturalEofSource source) {
    switch (source) {
        case NaturalEofSource::EofReachedProperty:
            return "eof_reached";
        case NaturalEofSource::EndFile:
            return "end_file";
        default:
            return "none";
    }
}

}  // namespace hongguo
