#include "hongguo_player_view.hpp"

#include <borealis/core/application.hpp>
#include <nanovg.h>

#include "hongguo/native_log.hpp"
#include "mpv_core.hpp"

HongguoPlayerView::HongguoPlayerView() {
    // Focus stays on chrome controls until user moves; avoids MPV init on pushActivity focus.
    this->setFocusable(false);
    setHideHighlight(true);
    setHideHighlightBackground(true);
    setHideHighlightBorder(true);
    // Opaque NanoVG background is flushed at nvgEndFrame, after MPV's direct GL draw (MPV_USE_FB).
    setBackgroundColor(nvgRGBA(0, 0, 0, 0));
}

// PlayerActivity owns the process-global MPV lease. View destruction is
// deferred by Borealis, so stopping here could terminate a newer activity.
HongguoPlayerView::~HongguoPlayerView() {
    on_status_ = nullptr;
    on_tick_ = nullptr;
}

void HongguoPlayerView::setMedia(const std::string& url, const std::string& referer, const std::string& user_agent) {
    pending_url_ = url;
    referer_ = referer;
    user_agent_ = user_agent;
    loaded_ = false;
    buffering_ = false;
}

void HongguoPlayerView::setVideoRotate(int degrees) {
    rotation_ = ((degrees % 360) + 360) % 360;
    auto& mpv = MPVCore::instance();
    if (!mpv.isValid()) return;
    mpv.command_async("set", "video-rotate", std::to_string(rotation_));
}

void HongguoPlayerView::setImmersive(bool immersive) {
    immersive_ = immersive;
    setHideHighlight(true);
    setPadding(immersive ? 0.f : 0.f);
}

void HongguoPlayerView::play() {
    if (pending_url_.empty()) return;
    auto& mpv = MPVCore::instance();
    if (!mpv.isValid()) {
        reportStatus("播放器初始化失败");
        return;
    }
    buffering_ = true;
    reportStatus("缓冲中…");
    std::string extra = "referrer=\"" + referer_ + "\",user-agent=\"" + user_agent_ + "\"";
    mpv.setUrl(pending_url_, extra);
    mpv.setAspect("-1");
    setVideoRotate(rotation_);
    mpv.resume();
    MPVCore::disableDimming(true);
}

void HongguoPlayerView::pause() {
    if (!MPVCore::instance().isValid()) return;
    MPVCore::instance().pause();
}

void HongguoPlayerView::resume() {
    if (!MPVCore::instance().isValid()) return;
    MPVCore::instance().resume();
}

void HongguoPlayerView::togglePause() {
    auto& mpv = MPVCore::instance();
    if (!mpv.isValid()) return;
    if (mpv.isPaused())
        mpv.resume();
    else
        mpv.pause();
}

void HongguoPlayerView::setMuted(bool muted) {
    muted_ = muted;
    auto& mpv = MPVCore::instance();
    if (!mpv.isValid()) return;
    if (muted) {
        saved_volume_ = MPVCore::VIDEO_VOLUME;
        mpv.setVolume(0);
    } else {
        mpv.setVolume(saved_volume_ > 0 ? saved_volume_ : MPVCore::VIDEO_VOLUME);
    }
}

void HongguoPlayerView::stop() {
    auto& mpv = MPVCore::instance();
    if (mpv.isValid()) mpv.stop();
    MPVCore::disableDimming(false);
    loaded_ = false;
    buffering_ = false;
}

void HongguoPlayerView::seekRelative(int seconds) {
    if (!MPVCore::instance().isValid()) return;
    MPVCore::instance().seekRelative(seconds);
}

void HongguoPlayerView::seekAbsolute(int64_t seconds) {
    if (!MPVCore::instance().isValid()) return;
    if (seconds < 0) seconds = 0;
    MPVCore::instance().seek(seconds);
}

int64_t HongguoPlayerView::playbackPosition() const {
    return MPVCore::instance().isValid() ? MPVCore::instance().video_progress : 0;
}

int64_t HongguoPlayerView::mediaDuration() const {
    return MPVCore::instance().isValid() ? MPVCore::instance().duration : 0;
}

bool HongguoPlayerView::isPlaying() const {
    return MPVCore::instance().isValid() && MPVCore::instance().isPlaying();
}

bool HongguoPlayerView::isPaused() const {
    return MPVCore::instance().isValid() && MPVCore::instance().isPaused();
}

void HongguoPlayerView::reportStatus(const std::string& s) {
    if (on_status_) on_status_(s);
}

void HongguoPlayerView::updateMpvEvents() {
    auto& mpv = MPVCore::instance();
    if (!mpv.isValid()) return;
    mpv.eventMainLoop();
    if (mpv.mpv_error_code != 0 && mpv.isStopped()) {
        buffering_ = false;
        reportStatus("播放失败 (" + std::to_string(mpv.mpv_error_code) + ")");
        return;
    }
    if (on_tick_ && mpv.duration > 0) on_tick_(mpv.video_progress, mpv.duration);
    if (mpv.isPlaying() && !mpv.isPaused()) {
        loaded_ = true;
        buffering_ = false;
        if (mpv.duration > 0) {
            reportStatus("播放中");
        } else {
            reportStatus("播放中");
        }
    } else if (mpv.isPaused() && loaded_) {
        reportStatus("已暂停");
    } else if (buffering_) {
        if (mpv.cache_speed > 0)
            reportStatus("缓冲中… " + std::to_string(mpv.cache_speed / 1024) + " KB/s");
        else
            reportStatus("缓冲中…");
    } else if (mpv.isStopped() && loaded_) {
        reportStatus("已停止");
    }
}

void HongguoPlayerView::draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
                             brls::FrameContext* ctx) {
    Box::draw(vg, x, y, width, height, style, ctx);
    updateMpvEvents();
    const float pad = immersive_ ? 0.f : 6.f;
    const float vw = width - pad * 2;
    const float vh = height - pad * 2;
    const float vx = x + pad;
    const float vy = y + pad;
    video_area_ = brls::Rect(vx, vy, vw, vh);
    auto& mpv = MPVCore::instance();
#ifdef DEBUG
    static bool logged_mpv_draw = false;
    if (!logged_mpv_draw) {
        hongguo::nativeLog(mpv.isValid() ? "player: first_draw mpv valid" : "player: first_draw mpv not ready");
        logged_mpv_draw = true;
    }
#endif
    if (!mpv.isValid()) return;
    if (vw <= 0.f || vh <= 0.f) return;
    mpv.draw(video_area_, 1.f);
}

brls::View* HongguoPlayerView::getDefaultFocus() { return this; }
