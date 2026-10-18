#pragma once

#include <borealis/core/box.hpp>
#include <functional>
#include <string>

class HongguoPlayerView : public brls::Box {
public:
    HongguoPlayerView();
    ~HongguoPlayerView() override;

    void setMedia(const std::string& url, const std::string& referer, const std::string& user_agent);
    void setVideoRotate(int degrees);
    void setImmersive(bool immersive);
    bool immersive() const { return immersive_; }

    void play();
    void resume();
    void pause();
    void togglePause();
    void setMuted(bool muted);
    bool muted() const { return muted_; }
    void stop();
    void seekRelative(int seconds);
    void seekAbsolute(int64_t seconds);
    int64_t playbackPosition() const;
    int64_t mediaDuration() const;
    bool isPlaying() const;
    bool isPaused() const;

    void setOnStatus(std::function<void(const std::string&)> cb) { on_status_ = std::move(cb); }
    void setOnPlaybackTick(std::function<void(int64_t pos, int64_t dur)> cb) { on_tick_ = std::move(cb); }

    void draw(NVGcontext* vg, float x, float y, float width, float height, brls::Style style,
              brls::FrameContext* ctx) override;

    brls::View* getDefaultFocus() override;

private:
    void updateMpvEvents();
    void reportStatus(const std::string& s);

    brls::Rect video_area_{0, 0, 0, 0};
    int rotation_{0};
    bool immersive_{false};
    std::string pending_url_;
    std::string referer_;
    std::string user_agent_;
    std::function<void(const std::string&)> on_status_;
    std::function<void(int64_t, int64_t)> on_tick_;
    bool loaded_{false};
    bool buffering_{false};
    bool muted_{false};
    int saved_volume_{100};
};
