#include "hongguo/player_episode_navigation.hpp"
#include "hongguo/player_natural_eof.hpp"
#include "hongguo/player_playback_state.hpp"
#include "hongguo/player_owner_state.hpp"
#include "hongguo/test_assert.hpp"
#include "hongguo/types.hpp"
#include "ui/ui_lifetime.hpp"

#include <string>
#include <vector>

namespace {

using hongguo::EpisodeItem;
using hongguo::EpisodeNavStatus;
using hongguo::NaturalEofSource;
using hongguo::PlayerNaturalEofGate;
using hongguo::PlayerPlaybackState;

std::vector<EpisodeItem> sparseCatalog() {
    return {
        {EpisodeItem{"v1", 1, "s", true}},
        {EpisodeItem{"", 5, "s", true}},
        {EpisodeItem{"v3", 3, "s", false}},
        {EpisodeItem{"v7", 7, "s", true}},
    };
}

void gate_keep_open_eof_without_end_file() {
    PlayerNaturalEofGate gate;
    const uint64_t gen = 1;
    gate.onStartFile(gen);
    HONGGUO_TEST_ASSERT(!gate.onEofReachedChanged(gen, true).should_emit);
    gate.onFileLoaded(gen);
    const auto first = gate.onEofReachedChanged(gen, true);
    HONGGUO_TEST_ASSERT(first.should_emit);
    HONGGUO_TEST_ASSERT(first.source == NaturalEofSource::EofReachedProperty);
    HONGGUO_TEST_ASSERT(!gate.onEofReachedChanged(gen, true).should_emit);
    const auto end_file = gate.onEndFileEof(gen);
    HONGGUO_TEST_ASSERT(!end_file.should_emit);
}

void gate_end_file_fallback() {
    PlayerNaturalEofGate gate;
    const uint64_t gen = 2;
    gate.onStartFile(gen);
    gate.onFileLoaded(gen);
    const auto end_file = gate.onEndFileEof(gen);
    HONGGUO_TEST_ASSERT(end_file.should_emit);
    HONGGUO_TEST_ASSERT(end_file.source == NaturalEofSource::EndFile);
    HONGGUO_TEST_ASSERT(!gate.onEofReachedChanged(gen, true).should_emit);
}

void gate_manual_stop_and_error_block() {
    PlayerNaturalEofGate gate;
    const uint64_t gen = 3;
    gate.onStartFile(gen);
    gate.onFileLoaded(gen);
    gate.onPlaybackStopped(gen);
    HONGGUO_TEST_ASSERT(!gate.onEofReachedChanged(gen, true).should_emit);
    HONGGUO_TEST_ASSERT(!gate.onEndFileEof(gen).should_emit);

    gate.onStartFile(4);
    gate.onFileLoaded(4);
    gate.onFileError(4);
    HONGGUO_TEST_ASSERT(!gate.onEofReachedChanged(4, true).should_emit);
}

void gate_stop_before_eof_race() {
    PlayerNaturalEofGate gate;
    const uint64_t gen = 8;
    gate.onStartFile(gen);
    gate.onFileLoaded(gen);
    gate.onPlaybackStopped(gen);
    HONGGUO_TEST_ASSERT(!gate.onEofReachedChanged(gen, true).should_emit);
}

void gate_eof_before_loaded_ignored() {
    PlayerNaturalEofGate gate;
    const uint64_t gen = 5;
    gate.onStartFile(gen);
    HONGGUO_TEST_ASSERT(!gate.onEofReachedChanged(gen, true).should_emit);
}

void gate_stale_generation() {
    PlayerNaturalEofGate gate;
    gate.onStartFile(6);
    gate.onFileLoaded(6);
    HONGGUO_TEST_ASSERT(!gate.onEofReachedChanged(5, true).should_emit);
}

void gate_rearm_after_eof_cleared() {
    PlayerNaturalEofGate gate;
    const uint64_t gen = 9;
    gate.onStartFile(gen);
    gate.onFileLoaded(gen);
    HONGGUO_TEST_ASSERT(gate.onEofReachedChanged(gen, true).should_emit);
    HONGGUO_TEST_ASSERT(!gate.onEofReachedChanged(gen, true).should_emit);
    HONGGUO_TEST_ASSERT(!gate.onEofReachedChanged(gen, false).should_emit);
    const auto second = gate.onEofReachedChanged(gen, true);
    HONGGUO_TEST_ASSERT(second.should_emit);
    HONGGUO_TEST_ASSERT(!gate.onEndFileEof(gen).should_emit);
}

void playback_eof_keeps_loaded_duration() {
    PlayerPlaybackState playback;
    const uint64_t gen = playback.beginResolve();
    playback.onStartFile(gen);
    playback.onLoaded(gen);
    HONGGUO_TEST_ASSERT(playback.acceptTick(gen, 90, 100));
    HONGGUO_TEST_ASSERT(playback.queueNaturalEof(gen));
    playback.cancelNaturalEof(gen);
    HONGGUO_TEST_ASSERT(playback.durationKnown());
    HONGGUO_TEST_ASSERT(playback.acceptTick(gen, 95, 100));
    HONGGUO_TEST_ASSERT(playback.durationSeconds() == 100);
}

void playback_consume_keeps_loaded_until_switch() {
    PlayerPlaybackState playback;
    const uint64_t gen = playback.beginResolve();
    playback.onStartFile(gen);
    playback.onLoaded(gen);
    playback.acceptTick(gen, 80, 120);
    HONGGUO_TEST_ASSERT(playback.queueNaturalEof(gen));
    HONGGUO_TEST_ASSERT(playback.consumeNaturalEof(gen));
    HONGGUO_TEST_ASSERT(playback.durationKnown());
    HONGGUO_TEST_ASSERT(!playback.consumeNaturalEof(gen));
    playback.onStop(gen);
    HONGGUO_TEST_ASSERT(!playback.durationKnown());
}

void auto_next_cancel_paths() {
    PlayerPlaybackState playback;
    const uint64_t gen = playback.beginResolve();
    playback.onStartFile(gen);
    playback.onLoaded(gen);
    HONGGUO_TEST_ASSERT(playback.acceptTick(gen, 1, 60));
    HONGGUO_TEST_ASSERT(playback.queueNaturalEof(gen));
    playback.cancelNaturalEof(gen);
    HONGGUO_TEST_ASSERT(!playback.consumeNaturalEof(gen));
    HONGGUO_TEST_ASSERT(playback.durationKnown());

    hongguo::PlayerOwnerState owners;
    const uint64_t owner = owners.acquire();
    HONGGUO_TEST_ASSERT(playback.queueNaturalEof(gen));
    owners.release(owner);
    HONGGUO_TEST_ASSERT(!owners.owns(owner));
    playback.cancelNaturalEof(gen);

    hongguo::ui::UiLifetime life;
    const auto snap = life.snapshot();
    life.invalidate();
    HONGGUO_TEST_ASSERT(!hongguo::ui::UiLifetime::alive(snap));
}

void navigation_sparse_and_gaps() {
    const auto eps = sparseCatalog();
    const auto next = hongguo::findNextPlayableForAuto(eps, "v1", 1);
    HONGGUO_TEST_ASSERT(next.status == EpisodeNavStatus::Ok);
    HONGGUO_TEST_ASSERT(next.target.vid_index == 7);

    const auto skip_unavail = hongguo::findPlayableStep(eps, "v3", 3, 1);
    HONGGUO_TEST_ASSERT(skip_unavail.status == EpisodeNavStatus::Ok);
    HONGGUO_TEST_ASSERT(skip_unavail.target.vid == "v7");

    const auto last = hongguo::findNextPlayableForAuto(eps, "v7", 7);
    HONGGUO_TEST_ASSERT(last.status == EpisodeNavStatus::AtListEnd);

    const auto prev = hongguo::findPlayableStep(eps, "v7", 7, -1);
    HONGGUO_TEST_ASSERT(prev.status == EpisodeNavStatus::Ok);
    HONGGUO_TEST_ASSERT(prev.target.vid_index == 1);
}

void navigation_duplicate_vid_index_prefers_vid() {
    const std::vector<EpisodeItem> dup{
        {EpisodeItem{"ep-a", 2, "s", true}},
        {EpisodeItem{"ep-b", 2, "s", true}},
        {EpisodeItem{"ep-c", 3, "s", true}},
    };
    const auto next = hongguo::findPlayableStep(dup, "ep-b", 2, 1);
    HONGGUO_TEST_ASSERT(next.status == EpisodeNavStatus::Ok);
    HONGGUO_TEST_ASSERT(next.target.vid == "ep-c");
    const auto prev = hongguo::findPlayableStep(dup, "ep-b", 2, -1);
    HONGGUO_TEST_ASSERT(prev.status == EpisodeNavStatus::Ok);
    HONGGUO_TEST_ASSERT(prev.target.vid == "ep-a");
}

void navigation_no_next_playable_gap() {
    const std::vector<EpisodeItem> tail_gap{
        {EpisodeItem{"a", 1, "s", true}},
        {EpisodeItem{"b", 2, "s", false}},
        {EpisodeItem{"c", 3, "s", false}},
    };
    const auto gap = hongguo::findPlayableStep(tail_gap, "a", 1, 1);
    HONGGUO_TEST_ASSERT(gap.status == EpisodeNavStatus::NoNextPlayable);
}

void navigation_single_and_empty() {
    const std::vector<EpisodeItem> one{{"only", 12, "s", true}};
    const auto end = hongguo::findNextPlayableForAuto(one, "only", 12);
    HONGGUO_TEST_ASSERT(end.status == EpisodeNavStatus::AtListEnd);
    const std::vector<EpisodeItem> empty;
    HONGGUO_TEST_ASSERT(hongguo::findPlayableStep(empty, "", 1, 1).status == EpisodeNavStatus::NoEpisodes);
}

}  // namespace

int main() {
    gate_keep_open_eof_without_end_file();
    gate_end_file_fallback();
    gate_manual_stop_and_error_block();
    gate_stop_before_eof_race();
    gate_eof_before_loaded_ignored();
    gate_stale_generation();
    gate_rearm_after_eof_cleared();
    playback_eof_keeps_loaded_duration();
    playback_consume_keeps_loaded_until_switch();
    auto_next_cancel_paths();
    navigation_sparse_and_gaps();
    navigation_duplicate_vid_index_prefers_vid();
    navigation_no_next_playable_gap();
    navigation_single_and_empty();
    std::printf("player_natural_eof_test: ok\n");
    return 0;
}
