#include "hongguo/player_playback_state.hpp"
#include "hongguo/player_focus_policy.hpp"
#include "hongguo/player_overlay_policy.hpp"
#include "hongguo/player_owner_state.hpp"
#include "hongguo/seek_interaction_state.hpp"
#include "ui/ui_lifetime.hpp"
#include "hongguo/test_assert.hpp"

#include <cmath>
#include <functional>
#include <iostream>
#include <limits>

int main() {
    using hongguo::PlayerPlaybackState;

    PlayerPlaybackState playback;
    const uint64_t first = playback.beginResolve();
    HONGGUO_TEST_ASSERT(!playback.durationKnown());
    HONGGUO_TEST_ASSERT(!playback.acceptTick(first, 10, 100));
    playback.onStartFile(first);
    HONGGUO_TEST_ASSERT(!playback.acceptTick(first, 0, 100));
    playback.onLoaded(first);
    HONGGUO_TEST_ASSERT(playback.acceptTick(first, 10, 100));
    HONGGUO_TEST_ASSERT(playback.durationKnown());
    HONGGUO_TEST_ASSERT(playback.durationSeconds() == 100);
    HONGGUO_TEST_ASSERT(playback.queueNaturalEof(first));
    HONGGUO_TEST_ASSERT(!playback.queueNaturalEof(first));
    HONGGUO_TEST_ASSERT(playback.consumeNaturalEof(first));
    HONGGUO_TEST_ASSERT(playback.durationKnown());
    playback.onStop(first);

    const uint64_t second = playback.beginResolve();
    HONGGUO_TEST_ASSERT(!playback.acceptTick(first, 20, 100));
    playback.onStartFile(second);
    playback.onLoaded(second);
    HONGGUO_TEST_ASSERT(playback.acceptTick(second, 1, 80));
    playback.onError(second);
    HONGGUO_TEST_ASSERT(!playback.durationKnown());
    HONGGUO_TEST_ASSERT(!playback.queueNaturalEof(second));

    const uint64_t third = playback.beginResolve();
    playback.onStartFile(third);
    playback.onLoaded(third);
    HONGGUO_TEST_ASSERT(playback.acceptTick(third, 79, 80));
    HONGGUO_TEST_ASSERT(playback.queueNaturalEof(third));
    playback.cancelNaturalEof(third);
    HONGGUO_TEST_ASSERT(!playback.consumeNaturalEof(third));
    HONGGUO_TEST_ASSERT(playback.durationKnown());

    const uint64_t fourth = playback.beginResolve();
    playback.onStartFile(fourth);
    playback.onLoaded(fourth);
    HONGGUO_TEST_ASSERT(playback.acceptTick(fourth, 79, 80));
    HONGGUO_TEST_ASSERT(playback.queueNaturalEof(fourth));
    playback.onError(fourth);
    HONGGUO_TEST_ASSERT(!playback.consumeNaturalEof(fourth));

    hongguo::SeekInteractionState seek;
    seek.setDuration(100);
    seek.updateLive(0.20f);
    seek.beginPreview();
    seek.preview(0.60f);
    seek.updateLive(0.30f);
    HONGGUO_TEST_ASSERT(std::abs(seek.displayProgress() - 0.60f) < 0.001f);
    seek.cancelPreview();
    HONGGUO_TEST_ASSERT(std::abs(seek.displayProgress() - 0.30f) < 0.001f);
    seek.beginPreview();
    seek.preview(0.75f);
    HONGGUO_TEST_ASSERT(seek.commitPreview().has_value());
    HONGGUO_TEST_ASSERT(!seek.commitPreview().has_value());
    seek.beginPreview();
    seek.preview(std::numeric_limits<float>::quiet_NaN());
    HONGGUO_TEST_ASSERT(!seek.commitPreview().has_value());
    seek.disable();
    HONGGUO_TEST_ASSERT(!seek.enabled());

    std::function<void()> queued;
    bool invoked = false;
    {
        hongguo::ui::UiLifetime owner;
        const auto life = owner.snapshot();
        queued = [life, &invoked]() {
            if (!hongguo::ui::UiLifetime::alive(life)) return;
            invoked = true;
        };
    }
    queued();
    HONGGUO_TEST_ASSERT(!invoked);

    hongguo::PlayerOwnerState owners;
    const uint64_t old_owner = owners.acquire();
    HONGGUO_TEST_ASSERT(owners.owns(old_owner));
    const uint64_t new_owner = owners.acquire();
    HONGGUO_TEST_ASSERT(!owners.owns(old_owner));
    HONGGUO_TEST_ASSERT(!owners.release(old_owner));
    HONGGUO_TEST_ASSERT(owners.owns(new_owner));
    HONGGUO_TEST_ASSERT(owners.release(new_owner));

    HONGGUO_TEST_ASSERT(
        hongguo::playerChromeFocusTarget(true, true) == hongguo::PlayerChromeFocusTarget::PlayButton);
    HONGGUO_TEST_ASSERT(
        hongguo::playerChromeFocusTarget(true, false) == hongguo::PlayerChromeFocusTarget::PlayerSurface);
    HONGGUO_TEST_ASSERT(
        hongguo::playerChromeFocusTarget(false, true) == hongguo::PlayerChromeFocusTarget::PlayButton);

    HONGGUO_TEST_ASSERT(hongguo::playerOverlayAllowsAutoHide(true, true, true, false, false, false, false, true));
    HONGGUO_TEST_ASSERT(!hongguo::playerOverlayAllowsAutoHide(true, true, true, true, false, false, false, true));
    HONGGUO_TEST_ASSERT(!hongguo::playerOverlayAllowsAutoHide(true, true, false, false, false, false, false, true));
    HONGGUO_TEST_ASSERT(!hongguo::playerOverlayAllowsAutoHide(true, false, true, false, false, false, false, true));
    HONGGUO_TEST_ASSERT(!hongguo::playerOverlayAllowsAutoHide(true, true, true, false, true, false, false, true));
    HONGGUO_TEST_ASSERT(!hongguo::playerOverlayAllowsAutoHide(true, true, true, false, false, false, true, true));

    std::cout << "player_state_test: ok\n";
    return 0;
}
