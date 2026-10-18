#include "hongguo_activities.hpp"

#include "hongguo_player_view.hpp"
#include "ui/brls_helpers.hpp"
#include "ui/brls_layout.hpp"
#include "ui/hongguo_seek_slider.hpp"
#include "ui/layout_diagnostics.hpp"
#include "ui/player_seek_controller.hpp"
#include "ui/chrome_icon_button.hpp"
#include "ui/player_chrome_button.hpp"
#include "ui/player_more_menu.hpp"
#include "ui/ui_theme.hpp"
#include "ui/system_status_bar.hpp"
#include "ui/ui_lifetime.hpp"

#include <borealis/core/application.hpp>
#include <borealis/core/thread.hpp>
#include <borealis/core/time.hpp>
#include <borealis/core/touch/tap_gesture.hpp>
#include <borealis/views/applet_frame.hpp>
#include <borealis/views/scrolling_frame.hpp>

#include "hongguo/catalog.hpp"
#include "hongguo/history.hpp"
#include "hongguo/hongguo_web.hpp"
#include "hongguo/http_client.hpp"
#include "hongguo/native_log.hpp"
#include "hongguo/player_layout.hpp"
#include "hongguo/frame_orientation_hook.h"
#include "hongguo/player_focus_policy.hpp"
#include "hongguo/player_owner_state.hpp"
#include "hongguo/player_playback_state.hpp"
#include "hongguo/screen_orientation_store.hpp"
#include "hongguo/main_ui_layout.hpp"
#include "hongguo/material_icons.hpp"
#include "hongguo/player_episode_grid.hpp"
#include "hongguo/player_episode_navigation.hpp"
#include "hongguo/player_overlay_policy.hpp"
#include "hongguo/player_overlay_runtime.hpp"
#include "hongguo/player_overlay_timer.hpp"
#include "hongguo/player_yoga_layout.hpp"
#include "hongguo/public_social.hpp"
#include "hongguo/telemetry.hpp"
#include "playback/event_helper.hpp"
#include "playback/mpv_core.hpp"

#include <cmath>
#include <memory>
#include <nanovg.h>
#include <vector>
#include <optional>

namespace hongguo::ui {

using namespace hongguo;

static void layoutWrapRowBox(brls::Box* box) {
    if (!box) return;
    box->setAxis(brls::Axis::ROW);
    layoutScrollContent(box);
    hongguo::applyYogaWrapRow(box->getYGNode(), hongguo::kPlayerEpisodeCellGap);
}

static int64_t overlayClockMs() {
    return static_cast<int64_t>(brls::getCPUTimeUsec() / 1000);
}

struct PlayResultWithHtml {
    PlayResult play;
    std::string html;
};

template <typename T>
static void runAsyncResult(const std::shared_ptr<RequestToken>& token, std::function<T()> work,
                           std::function<void(T)> on_ok, std::function<void(const std::string&)> on_err) {
    auto out = std::make_shared<std::optional<T>>();
    auto err = std::make_shared<std::string>();
    hongguo::runAsync(token, [work, out, err]() {
        try {
            *out = work();
        } catch (const std::exception& e) {
            *err = e.what();
        }
    }, [token, out, err, on_ok, on_err]() {
        if (!token->alive()) return;
        if (!err->empty()) {
            on_err(*err);
            return;
        }
        if (out->has_value()) on_ok(std::move(**out));
    });
}

static constexpr float kSidePanelW = 370.f;

using hongguo::icons::utf8;
using hongguo::icons::FORWARD_10;
using hongguo::icons::FULLSCREEN;
using hongguo::icons::FULLSCREEN_EXIT;
using hongguo::icons::MORE_HORIZ;
using hongguo::icons::PAUSE;
using hongguo::icons::PLAY;
using hongguo::icons::PLAYLIST_PLAY;
using hongguo::icons::REFRESH;
using hongguo::icons::REPLAY_10;
using hongguo::icons::ROTATE_RIGHT;
using hongguo::icons::SCREEN_LOCK;
using hongguo::icons::SKIP_NEXT;
using hongguo::icons::SKIP_PREVIOUS;
using hongguo::icons::SPEED;
using hongguo::icons::VOLUME_OFF;
using hongguo::icons::VOLUME_UP;

enum class SidePanelTab { Episodes = 0, Comments = 1, Recommend = 2 };

static PlayerOwnerState& globalPlaybackOwners() {
    static PlayerOwnerState owners;
    return owners;
}

class PlayerRootLayout : public brls::Box {
public:
    using LayoutFn = std::function<void(float w, float h)>;
    explicit PlayerRootLayout(LayoutFn fn) : Box(brls::Axis::ROW), fn_(std::move(fn)) {
        layoutFillWindow(this);
        setPadding(6);
    }
    void onLayout() override {
        Box::onLayout();
        if (fn_) fn_(getWidth(), getHeight());
    }

private:
    LayoutFn fn_;
};

class PlayerActivity : public brls::Activity {
public:
    PlayerActivity(std::string series_id, std::string title, std::string vid, int index, int episode_total,
                   const SeriesDetail* cached)
        : series_id_(std::move(series_id)),
          title_(std::move(title)),
          vid_(std::move(vid)),
          index_(index),
          episode_total_(episode_total) {
        token_ = std::make_shared<RequestToken>();
        social_token_ = std::make_shared<RequestToken>();
        rec_token_ = std::make_shared<RequestToken>();
        if (cached && !cached->episodes.empty()) {
            detail_ = *cached;
            detail_loaded_ = true;
            if (episode_total_ <= 0) episode_total_ = detail_.total;
        }
    }

    ~PlayerActivity() override {
        ui_life_.invalidate();
        playback_.onStop(playback_.generation());
        cancelPendingSeek();
        cancelOverlayAutoHide();
        if (eof_bound_) MPVCore::instance().getEvent()->unsubscribe(eof_sub_);
        stopOwnedPlayback(true);
        token_->cancel();
        social_token_->cancel();
        rec_token_->cancel();
    }

    void onPause() override {
        brls::Activity::onPause();
        overlay_runtime_.activity_foreground = false;
        cancelOverlayAutoHide();
    }

    void onResume() override {
        brls::Activity::onResume();
        overlay_runtime_.activity_foreground = true;
    }

    brls::View* createContentView() override {
        auto* layout_root = new PlayerRootLayout([this](float w, float h) { applyResponsiveLayout(w, h); });
        root_ = layout_root;

        left_col_ = new brls::Box(brls::Axis::COLUMN);
        layoutFlexFillRemaining(left_col_);

        title_label_ = makeLabel(title_ + " · 第" + std::to_string(index_) + "集");
        title_label_->setSingleLine(true);
        title_label_->setFontSize(22.f);
        layoutIntrinsicHeight(title_label_);
        left_col_->addView(title_label_);

        player_ = new HongguoPlayerView();
        layoutFlexFillRemaining(player_);
        player_->addGestureRecognizer(
            new brls::TapGestureRecognizer(player_, [this]() {
                if (fullscreen_) setFullscreenOverlayVisible(!fullscreen_overlay_visible_);
            }));
        left_col_->addView(player_);

        transport_ = new brls::Box(brls::Axis::COLUMN);
        layoutIntrinsicHeight(transport_);
        transport_->setPadding(8, 10, 8, 10);
        transport_->setCornerRadius(0.f);

        auto* seek_row = new brls::Box(brls::Axis::ROW);
        layoutIntrinsicHeight(seek_row);
        time_elapsed_ = makeLabel("00:00");
        duration_label_ = makeLabel("--:--");
        layoutIntrinsicHeight(time_elapsed_);
        layoutIntrinsicHeight(duration_label_);
        seek_slider_ = new HongguoSeekSlider();
        layoutFlexFillRemaining(seek_slider_);
        seek_row->addView(time_elapsed_);
        seek_row->addView(seek_slider_);
        seek_row->addView(duration_label_);
        transport_->addView(seek_row);

        controls_ = new brls::Box(brls::Axis::COLUMN);
        layoutIntrinsicHeight(controls_);
        controls_->setPadding(2);
        control_row1_ = new brls::Box(brls::Axis::ROW);
        control_row2_ = new brls::Box(brls::Axis::ROW);
        layoutIntrinsicHeight(control_row1_);
        layoutIntrinsicHeight(control_row2_);
        bindMainControls(control_row1_, control_row2_);
        controls_->addView(control_row1_);
        controls_->addView(control_row2_);
        transport_->addView(controls_);
        fullscreen_status_ = new SystemStatusBar();
        fullscreen_status_->setVisibility(brls::Visibility::GONE);
        transport_->addView(fullscreen_status_);

        left_col_->addView(transport_);

        status_ = makeLabel("准备播放…");
        layoutIntrinsicHeight(status_);
        left_col_->addView(status_);

        side_panel_ = new brls::Box(brls::Axis::COLUMN);
        side_panel_->setGrow(0.f);
        side_panel_->setShrink(0.f);
        side_panel_->setWidth(kSidePanelW);
        side_panel_->setMinWidth(kSidePanelW);
        side_panel_->setMaxWidth(kSidePanelW);
        buildSideTabs();

        layout_root->addView(left_col_);
        layout_root->addView(side_panel_);

        seek_ctrl_.bind(seek_slider_, time_elapsed_, duration_label_);
        seek_ctrl_.setOnSeek([this](int64_t sec) {
            bumpOverlayInteraction();
            const bool was_playing = player_->isPlaying() && !player_->isPaused();
            player_->seekAbsolute(sec);
            if (was_playing) player_->resume();
        });

        player_->setOnPlaybackTick([this](int64_t pos, int64_t dur) {
            if (!playback_.acceptTick(mpv_event_gen_, pos, dur)) return;
            seek_ctrl_.setDurationKnown(true, playback_.durationSeconds());
            seek_ctrl_.syncFromPlayback(pos, dur);
            updatePlayButtonLabel();
            const bool dragging = seek_slider_ && seek_slider_->isDragging();
            if (dragging && !overlay_seek_drag_prev_) overlay_runtime_.onSeekInteractionBegin();
            else if (!dragging && overlay_seek_drag_prev_) overlay_runtime_.onSeekInteractionEnd();
            overlay_seek_drag_prev_ = dragging;
            const auto elig = overlay_runtime_.observeAutoHideEligibility(
                overlayClockMs(), fullscreen_, fullscreen_overlay_visible_, player_->isPlaying(), player_->isPaused(),
                dragging, playback_error_);
            if (elig.should_arm_delay) scheduleOverlayHideDelay();
            overlay_runtime_.timer.onPlaybackTick(overlayClockMs());
            queueOverlayHideIfDue();
        });
        player_->setOnStatus([this](const std::string& s) {
            if (status_) status_->setText(s);
        });

        auto* body = wrapContentWithStatusFooter(layout_root);
        frame_ = new brls::AppletFrame(body);
        frame_->setTitle("播放");
        frame_->registerAction("返回", brls::BUTTON_B, [this](brls::View*) {
            if (fullscreen_) {
                setFullscreen(false);
                return true;
            }
            stopOwnedPlayback(true);
            brls::Application::popActivity();
            return true;
        });
        frame_->registerAction("全屏", brls::BUTTON_X, [this](brls::View*) {
            setFullscreen(!fullscreen_);
            return true;
        });
        frame_->registerAction("控件", brls::BUTTON_RB, [this](brls::View*) {
            if (!fullscreen_) return false;
            if (fullscreen_overlay_visible_) refreshOverlayIdleDeadline();
            toggleFullscreenOverlayDeferred();
            return true;
        }, true);
        const auto reveal_overlay = [this](brls::View*) {
            if (!fullscreen_) return false;
            if (fullscreen_overlay_visible_) {
                refreshOverlayIdleDeadline();
                return false;
            }
            setFullscreenOverlayVisible(true);
            return true;
        };
        for (brls::ControllerButton nav :
             {brls::BUTTON_NAV_UP, brls::BUTTON_NAV_DOWN, brls::BUTTON_NAV_LEFT, brls::BUTTON_NAV_RIGHT}) {
            frame_->registerAction("显示控件", nav, reveal_overlay, true);
        }
        frame_->registerAction("暂停", brls::BUTTON_Y, [this](brls::View*) {
            if (!player_) return true;
            if (fullscreen_ && !fullscreen_overlay_visible_) setFullscreenOverlayVisible(true);
            else if (fullscreen_ && fullscreen_overlay_visible_ && overlayCanAutoHide()) refreshOverlayIdleDeadline();
            player_->togglePause();
            updatePlayButtonLabel();
            return true;
        });

        eof_sub_ = MPVCore::instance().getEvent()->subscribe([this](MpvEventEnum e) {
            auto& mpv = MPVCore::instance();
            if (e == MpvEventEnum::START_FILE) {
                mpv_event_gen_ = requested_gen_;
                playback_.onStartFile(mpv_event_gen_);
                seek_ctrl_.setDurationKnown(false, 0);
                return;
            }
            if (e == MpvEventEnum::MPV_LOADED) {
                playback_.onLoaded(mpv_event_gen_);
                return;
            }
            if (e == MpvEventEnum::UPDATE_DURATION || e == MpvEventEnum::UPDATE_PROGRESS) {
                if (playback_.acceptTick(mpv_event_gen_, mpv.video_progress, mpv.duration)) {
                    seek_ctrl_.setDurationKnown(true, playback_.durationSeconds());
                    seek_ctrl_.syncFromPlayback(mpv.video_progress, mpv.duration);
                }
                return;
            }
            if (e == MpvEventEnum::MPV_FILE_ERROR) {
                playback_.onError(mpv_event_gen_);
                if (mpv_event_gen_ == playback_.generation()) seek_ctrl_.setDurationKnown(false, 0);
                return;
            }
            if (e == MpvEventEnum::MPV_STOP) {
                playback_.onStop(mpv_event_gen_);
                if (mpv_event_gen_ == playback_.generation()) seek_ctrl_.setDurationKnown(false, 0);
                return;
            }
            if (e != MpvEventEnum::END_OF_FILE || !detail_loaded_) return;
            const uint64_t gen = mpv_event_gen_;
            if (!playback_.queueNaturalEof(gen)) return;
            if (!auto_next_) {
                playback_.cancelNaturalEof(gen);
                return;
            }
            const bool auto_next_at_eof = auto_next_;
            const auto life = ui_life_.snapshot();
            const uint64_t owner_token = playback_owner_token_;
            brls::Threading::sync([life, gen, auto_next_at_eof, owner_token, this]() {
                if (!UiLifetime::alive(life)) return;
                if (!auto_next_ || !auto_next_at_eof) {
                    playback_.cancelNaturalEof(gen);
                    return;
                }
                if (!globalPlaybackOwners().owns(owner_token)) {
                    playback_.cancelNaturalEof(gen);
                    return;
                }
                if (!playback_.consumeNaturalEof(gen)) return;
                advanceAfterNaturalEof();
            });
        });
        eof_bound_ = true;

        applyResponsiveLayout(brls::Application::contentWidth, brls::Application::contentHeight);
        loadDetailAndPlay();
        return frame_;
    }

private:
    void bindMainControls(brls::Box* row1, brls::Box* row2) {
        auto* prev = new ChromeIconButton(utf8(SKIP_PREVIOUS), "上集");
        auto* back10 = new ChromeIconButton(utf8(REPLAY_10), "-10秒");
        play_btn_ = new ChromeIconButton(utf8(PAUSE), "暂停", true);
        focus_play_ = play_btn_;
        auto* fwd10 = new ChromeIconButton(utf8(FORWARD_10), "+10秒");
        auto* next = new ChromeIconButton(utf8(SKIP_NEXT), "下集");
        mute_btn_ = new ChromeIconButton(utf8(VOLUME_UP), "音量");
        speed_btn_ = new ChromeIconButton(utf8(SPEED), "1.0x");
        fs_btn_ = new ChromeIconButton(utf8(FULLSCREEN), "全屏");
        more_btn_ = new ChromeIconButton(utf8(MORE_HORIZ), "更多");

        prev->bindAction([this]() {
            bumpOverlayInteraction();
            switchEpisode(-1);
        });
        back10->bindAction([this]() {
            bumpOverlayInteraction();
            player_->seekRelative(-10);
        });
        play_btn_->bindAction([this]() {
            bumpOverlayInteraction();
            player_->togglePause();
            updatePlayButtonLabel();
        });
        fwd10->bindAction([this]() {
            bumpOverlayInteraction();
            player_->seekRelative(10);
        });
        next->bindAction([this]() {
            bumpOverlayInteraction();
            switchEpisode(1);
        });
        mute_btn_->bindAction([this]() {
            bumpOverlayInteraction();
            player_->setMuted(!player_->muted());
            updateMuteButtonLabel();
        });
        speed_btn_->bindAction([this]() {
            bumpOverlayInteraction();
            cycleSpeed();
        });
        fs_btn_->bindAction([this]() {
            bumpOverlayInteraction();
            setFullscreen(!fullscreen_);
        });
        more_btn_->bindAction([this]() {
            bumpOverlayInteraction();
            openMoreMenu();
        });

        chrome_buttons_ = {prev, back10, play_btn_, fwd10, next, mute_btn_, speed_btn_, fs_btn_, more_btn_};
        row1->setPadding(2);
        row2->setPadding(2);
        for (ChromeIconButton* b : {prev, back10, play_btn_, fwd10, next}) {
            b->setShrink(1.f);
            b->setGrow(0.f);
            row1->addView(b);
        }
        for (ChromeIconButton* b : {mute_btn_, speed_btn_, fs_btn_, more_btn_}) {
            b->setShrink(1.f);
            b->setGrow(0.f);
            row2->addView(b);
        }
        applyTransportChromeStyle();
        updatePlayButtonLabel();
        updateMuteButtonLabel();
        updateFullscreenButtonLabel();
        updateSpeedButtonLabel();
    }

    void openMoreMenu() {
        const auto life = ui_life_.snapshot();
        PlayerMoreMenuActions actions;
        actions.on_rotate = [life, this]() {
            if (!UiLifetime::alive(life)) return;
            bumpOverlayInteraction();
            rotation_ = (rotation_ + 90) % 360;
            player_->setVideoRotate(rotation_);
            if (status_ && (rotation_ == 90 || rotation_ == 270))
                status_->setText("竖屏视频 · 与屏幕方向独立");
        };
        actions.on_screen_orientation = [life, this]() {
            if (!UiLifetime::alive(life)) return;
            bumpOverlayInteraction();
            pushScreenOrientationPicker();
        };
        actions.on_toggle_auto_next = [life, this]() {
            if (!UiLifetime::alive(life)) return;
            bumpOverlayInteraction();
            auto_next_ = !auto_next_;
        };
        actions.on_retry = [life, this]() {
            if (!UiLifetime::alive(life)) return;
            bumpOverlayInteraction();
            playback_error_ = false;
            resolvePlayUrl();
        };
        pushPlayerMoreMenu(
            actions, auto_next_, rotation_,
            [life, this]() {
                if (!UiLifetime::alive(life)) return;
                ++overlay_menu_depth_;
                overlay_runtime_.menu_hold = true;
                cancelOverlayAutoHide();
            },
            [life, this]() {
                if (!UiLifetime::alive(life)) return;
                if (overlay_menu_depth_ > 0) --overlay_menu_depth_;
                overlay_runtime_.menu_hold = overlay_menu_depth_ > 0;
                if (overlay_runtime_.activity_foreground && fullscreen_ && fullscreen_overlay_visible_)
                    refreshOverlayIdleDeadline();
            },
            [life, this]() {
                if (!UiLifetime::alive(life)) return;
                if (!overlay_runtime_.activity_foreground) return;
                applyPlayerChromeFocus();
                if (fullscreen_ && fullscreen_overlay_visible_) refreshOverlayIdleDeadline();
            });
    }

    void applyTransportChromeStyle() {
        const auto visual = fullscreen_ ? ChromeVisualStyle::DarkOverlay : ChromeVisualStyle::Light;
        for (ChromeIconButton* b : chrome_buttons_) {
            if (b) b->setVisualStyle(visual);
        }
        const NVGcolor time_color =
            fullscreen_ ? nvgRGBA(255, 255, 255, 230) : theme::ink();
        if (time_elapsed_) time_elapsed_->setTextColor(time_color);
        if (duration_label_) duration_label_->setTextColor(time_color);
    }

    void buildSideTabs() {
        auto* tab_row = new brls::Box(brls::Axis::ROW);
        layoutIntrinsicHeight(tab_row);
        tab_episodes_ = makeButton("分集");
        tab_comments_ = makeButton("评论");
        tab_recommend_ = makeButton("推荐");
        bindButtonAction(tab_episodes_, [this]() { showSideTab(SidePanelTab::Episodes); });
        bindButtonAction(tab_comments_, [this]() { showSideTab(SidePanelTab::Comments); });
        bindButtonAction(tab_recommend_, [this]() { showSideTab(SidePanelTab::Recommend); });
        for (brls::Button* t : {tab_episodes_, tab_comments_, tab_recommend_}) {
            layoutIntrinsicHeight(t);
            t->setGrow(1.f);
            tab_row->addView(t);
        }
        side_panel_->addView(tab_row);

        tab_body_ = new brls::Box(brls::Axis::COLUMN);
        layoutFlexFillRemaining(tab_body_);

        ep_pager_ = new brls::Box(brls::Axis::COLUMN);
        layoutIntrinsicHeight(ep_pager_);

        ep_scroll_ = new brls::ScrollingFrame();
        layoutFlexScrollArea(ep_scroll_);
        ep_panel_ = new brls::Box(brls::Axis::COLUMN);
        layoutScrollContent(ep_panel_);
        ep_scroll_->setContentView(ep_panel_);

        comment_scroll_ = new brls::ScrollingFrame();
        layoutFlexScrollArea(comment_scroll_);
        comment_panel_ = new brls::Box(brls::Axis::COLUMN);
        layoutScrollContent(comment_panel_);
        comment_scroll_->setContentView(comment_panel_);

        rec_scroll_ = new brls::ScrollingFrame();
        layoutFlexScrollArea(rec_scroll_);
        rec_panel_ = new brls::Box(brls::Axis::COLUMN);
        layoutScrollContent(rec_panel_);
        rec_scroll_->setContentView(rec_panel_);

        tab_body_->addView(ep_pager_);
        tab_body_->addView(ep_scroll_);
        tab_body_->addView(comment_scroll_);
        tab_body_->addView(rec_scroll_);
        side_panel_->addView(tab_body_);
        showSideTab(SidePanelTab::Episodes);
    }

    void showSideTab(SidePanelTab tab) {
        active_tab_ = tab;
        ep_pager_->setVisibility(tab == SidePanelTab::Episodes ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
        ep_scroll_->setVisibility(tab == SidePanelTab::Episodes ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
        comment_scroll_->setVisibility(tab == SidePanelTab::Comments ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
        rec_scroll_->setVisibility(tab == SidePanelTab::Recommend ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
        if (tab == SidePanelTab::Recommend && !rec_loaded_) loadRecommendations();
    }

    void applyResponsiveLayout(float content_w, float content_h) {
        if (!root_ || !left_col_ || !side_panel_ || !player_) return;
        const auto m = playerLayoutForContentSize(content_w, content_h);
        const bool stack = m.stacked && !fullscreen_;
        const int mode_key = stack ? 1 : 0;
        if (layout_w_ == content_w && layout_h_ == content_h && layout_mode_ == mode_key && layout_fullscreen_ == fullscreen_)
            return;
        layout_w_ = content_w;
        layout_h_ = content_h;
        layout_mode_ = mode_key;
        layout_fullscreen_ = fullscreen_;
        std::vector<YGNodeRef> button_nodes;
        for (brls::View* view : control_row1_->getChildren()) button_nodes.push_back(view->getYGNode());
        for (brls::View* view : control_row2_->getChildren()) button_nodes.push_back(view->getYGNode());
        applyPlayerChromeYoga(
            {root_->getYGNode(), left_col_->getYGNode(), title_label_->getYGNode(), player_->getYGNode(),
             transport_->getYGNode(), seek_slider_->getParent()->getYGNode(), controls_->getYGNode(),
             control_row1_->getYGNode(), control_row2_->getYGNode(), fullscreen_status_->getYGNode(),
             status_->getYGNode(), side_panel_->getYGNode(), play_btn_ ? play_btn_->getYGNode() : nullptr,
             std::move(button_nodes)},
            content_w, content_h, fullscreen_, fullscreen_overlay_visible_);
        if (tab_body_ && ep_pager_ && ep_scroll_) {
            applyPlayerEpisodeSideYoga(tab_body_->getYGNode(), ep_pager_->getYGNode(), ep_scroll_->getYGNode(), 0.f);
        }
        if (!fullscreen_ && side_panel_ && active_tab_ == SidePanelTab::Episodes) {
            const float inner = std::max(120.f, side_panel_->getWidth() - 16.f);
            if (std::abs(episode_side_inner_w_ - inner) > 2.f) {
                episode_side_inner_w_ = inner;
                const auto life = ui_life_.snapshot();
                const uint64_t gen = ++episode_reflow_gen_;
                brls::Threading::sync([life, gen, this]() {
                    if (!UiLifetime::alive(life) || gen != episode_reflow_gen_) return;
                    if (detail_loaded_) populateEpisodePanel(false);
                });
            }
        }
#ifdef DEBUG
        if (content_w > 10.f && content_h > 10.f) {
            static int last_mode = -1;
            const int mode = stack ? 1 : 0;
            if (mode != last_mode) {
                last_mode = mode;
                logViewRect("player_video", player_);
                logViewRect("player_side", side_panel_);
                nativeLog(std::string("player: layout ") + (stack ? "portrait" : "landscape") + " w=" +
                          std::to_string(content_w));
            }
        }
#endif
    }

    void restoreFocusAfterPanelRebuild(brls::View* visible_sidebar_tab = nullptr) {
        if (!overlay_runtime_.activity_foreground) return;
        if (fullscreen_) {
            applyPlayerChromeFocus();
            return;
        }
        if (visible_sidebar_tab)
            brls::Application::giveFocus(visible_sidebar_tab);
        else if (tab_episodes_)
            brls::Application::giveFocus(tab_episodes_);
    }

    void clearPanelOnMain(brls::Box* panel, brls::View* stable_focus = nullptr) {
        if (!panel) return;
        restoreFocusAfterPanelRebuild(stable_focus);
        while (!panel->getChildren().empty()) panel->removeView(panel->getChildren().front());
    }

    void populateEpisodePanel(bool jump_page_to_playing = false) {
        if (!ep_panel_ || !ep_pager_) return;
        if (jump_page_to_playing && detail_loaded_ && !detail_.episodes.empty()) {
            const int pos = episodeListPositionForVidIndex(detail_.episodes, index_);
            if (pos >= 0) episode_page_ = episodePageForListPosition(pos, kPlayerEpisodePageSize);
        }
        const auto life = ui_life_.snapshot();
        const uint64_t panel_gen = ++episode_panel_gen_;
        const int restore_idx = index_;
        const std::string restore_vid = vid_;
        brls::Threading::sync([this, life, panel_gen, restore_idx, restore_vid]() {
            if (!UiLifetime::alive(life) || !ep_panel_ || !ep_pager_) return;
            if (panel_gen != episode_panel_gen_) return;
            restoreFocusAfterPanelRebuild(tab_episodes_);
            while (!ep_pager_->getChildren().empty()) ep_pager_->removeView(ep_pager_->getChildren().front());
            clearPanelOnMain(ep_panel_, tab_episodes_);
            if (!detail_loaded_) {
                ep_panel_->addView(makeLabel("加载分集…"));
                return;
            }
            const int total = static_cast<int>(detail_.episodes.size());
            if (total <= 0) {
                ep_panel_->addView(makeLabel("暂无分集"));
                return;
            }
            const int pages = episodePageCount(total, kPlayerEpisodePageSize);
            if (episode_page_ >= pages) episode_page_ = pages - 1;
            if (episode_page_ < 0) episode_page_ = 0;
            auto style_pager_button = [](brls::Button* b) {
                b->setFontSize(18.f);
                b->setHeight(32.f);
                b->setMinHeight(32.f);
                b->setMaxHeight(32.f);
                b->setPadding(4, 8, 4, 8);
                b->setShrink(0.f);
            };
            if (pages > 1) {
                auto* nav = new brls::Box(brls::Axis::ROW);
                layoutIntrinsicHeight(nav);
                nav->setPadding(2);
                nav->setHeight(34.f);
                nav->setMinHeight(34.f);
                if (episode_page_ > 0) {
                    auto* p = makeButton("上页");
                    style_pager_button(p);
                    bindButtonAction(p, [this]() {
                        episode_page_--;
                        populateEpisodePanel(false);
                    });
                    nav->addView(p);
                }
                auto* page_label = makeLabel(std::to_string(episode_page_ + 1) + "/" + std::to_string(pages) + "·" +
                                             std::to_string(total) + "集");
                page_label->setFontSize(18.f);
                page_label->setSingleLine(true);
                page_label->setGrow(1.f);
                page_label->setShrink(1.f);
                nav->addView(page_label);
                if (episode_page_ + 1 < pages) {
                    auto* n = makeButton("下页");
                    style_pager_button(n);
                    bindButtonAction(n, [this]() {
                        episode_page_++;
                        populateEpisodePanel(false);
                    });
                    nav->addView(n);
                }
                ep_pager_->addView(nav);
            }
            const float layout_w =
                side_panel_ && side_panel_->getWidth() > 40.f ? side_panel_->getWidth() - 16.f : kSidePanelW - 16.f;
            const float panel_w = std::max(120.f, layout_w);
            const float cell_w = episodeCellWidth(panel_w);
            const int start = episodeRangeStart(episode_page_, kPlayerEpisodePageSize);
            const int end = episodeRangeEnd(episode_page_, total, kPlayerEpisodePageSize);
            const int cols = episodeColumnsForPanel(panel_w, cell_w);
            const int row_count = std::max(1, (end - start + cols - 1) / cols);
            ep_panel_->setMinHeight(episodeGridContentMinHeight(row_count));
            auto* wrap = new brls::Box(brls::Axis::ROW);
            layoutWrapRowBox(wrap);
            int current_cell_index = -1;
            for (int i = start; i < end; ++i) {
                const auto& ep = detail_.episodes[static_cast<size_t>(i)];
                const std::string label = std::to_string(ep.vid_index);
                auto* cell = makeButton(label);
                cell->setFontSize(kPlayerEpisodeLabelFont);
                cell->setPadding(kPlayerEpisodeCellPadY, kPlayerEpisodeCellPadX, kPlayerEpisodeCellPadY,
                                 kPlayerEpisodeCellPadX);
                cell->setWidth(cell_w);
                cell->setMinWidth(cell_w);
                cell->setMaxWidth(cell_w);
                cell->setHeight(kPlayerEpisodeCellH);
                cell->setMinHeight(kPlayerEpisodeCellH);
                cell->setShrink(0.f);
                cell->setCornerRadius(8.f);
                if (!ep.web_available) {
                    cell->setState(brls::ButtonState::DISABLED);
                    cell->setTextColor(nvgRGBA(120, 112, 108, 255));
                    cell->setBackgroundColor(nvgRGBA(245, 242, 240, 255));
                } else if ((!restore_vid.empty() && ep.vid == restore_vid) ||
                           (restore_vid.empty() && ep.vid_index == restore_idx)) {
                    current_cell_index = i - start;
                    styleChromeButton(cell, ChromeButtonKind::Selected);
                    bindButtonAction(cell, [this, idx = ep.vid_index, v = ep.vid]() {
                        index_ = idx;
                        vid_ = v;
                        populateEpisodePanel(true);
                    });
                } else {
                    styleChromeButton(cell, ChromeButtonKind::Normal);
                    bindButtonAction(cell, [this, idx = ep.vid_index, v = ep.vid]() {
                        index_ = idx;
                        vid_ = v;
                        switchEpisode(0);
                    });
                }
                wrap->addView(cell);
            }
            ep_panel_->addView(wrap);
            const int scroll_cell_index = current_cell_index;
            brls::Threading::sync([life, panel_gen, scroll_cell_index, wrap, this]() {
                if (!UiLifetime::alive(life) || panel_gen != episode_panel_gen_) return;
                if (!ep_scroll_ || !ep_panel_ || !wrap) return;
                if (scroll_cell_index < 0) {
                    ep_scroll_->setContentOffsetY(0, false);
                    return;
                }
                const auto& kids = wrap->getChildren();
                if (scroll_cell_index >= static_cast<int>(kids.size())) {
                    ep_scroll_->setContentOffsetY(0, false);
                    return;
                }
                brls::View* cell = kids[static_cast<size_t>(scroll_cell_index)];
                const float offset = episodeScrollOffsetClamped(
                    episodeCellOffsetInPanel(cell->getY(), ep_panel_->getY()), ep_panel_->getHeight(),
                    ep_scroll_->getHeight());
                ep_scroll_->setContentOffsetY(offset, false);
            });
            restoreFocusAfterPanelRebuild(tab_episodes_);
        });
    }

    void renderComments(const PublicSocialDetails& social) {
        restoreFocusAfterPanelRebuild(tab_comments_);
        clearPanelOnMain(comment_panel_, tab_comments_);
        if (!social.success) {
            comment_panel_->addView(makeLabel("评论加载失败: " + social.error));
            auto* retry = makeButton("重试");
            bindButtonAction(retry, [this]() {
                restoreFocusAfterPanelRebuild(tab_comments_);
                const auto life = ui_life_.snapshot();
                brls::Threading::sync([life, this]() {
                    if (!UiLifetime::alive(life)) return;
                    loadCommentsFromCache();
                });
            });
            comment_panel_->addView(retry);
            return;
        }
        if (social.rating.has_value()) {
            std::string meta = "评分 " + std::to_string(*social.rating);
            if (social.rating_count.has_value()) meta += " · " + std::to_string(*social.rating_count) + "人";
            comment_panel_->addView(makeLabel(meta));
        } else {
            comment_panel_->addView(makeLabel("暂无评分"));
        }
        comment_panel_->addView(makeLabel(social.source_notice));
        if (social.episode_reviews.empty()) {
            comment_panel_->addView(makeLabel("暂无本集公开评论"));
            return;
        }
        for (const auto& r : social.episode_reviews) {
            std::string head = r.author.empty() ? "观众" : r.author;
            if (r.likes.has_value()) head += " · " + std::to_string(*r.likes) + "赞";
            if (r.rating.has_value()) head += " ★" + std::to_string(*r.rating);
            auto* h = makeLabel(head);
            h->setSingleLine(false);
            comment_panel_->addView(h);
            auto* body = makeLabel(r.content);
            body->setSingleLine(false);
            comment_panel_->addView(body);
        }
    }

    void loadCommentsFromCache() {
        social_token_->cancel();
        social_token_ = std::make_shared<RequestToken>();
        const auto st = social_token_;
        restoreFocusAfterPanelRebuild(tab_comments_);
        clearPanelOnMain(comment_panel_, tab_comments_);
        if (play_html_.empty()) {
            comment_panel_->addView(makeLabel("播放页加载后显示评论"));
            return;
        }
        comment_panel_->addView(makeLabel("评论加载中…"));
        runAsyncResult<PublicSocialDetails>(
            st,
            [html = play_html_, sid = series_id_, v = vid_]() { return parsePublicDetailsFromHtml(html, sid, v); },
            [this, st](PublicSocialDetails d) {
                if (!st->alive()) return;
                renderComments(d);
            },
            [this, st](const std::string& e) {
                if (!st->alive()) return;
                restoreFocusAfterPanelRebuild(tab_comments_);
                clearPanelOnMain(comment_panel_, tab_comments_);
                comment_panel_->addView(makeLabel("评论错误: " + e));
            });
    }

    void loadRecommendations() {
        rec_token_->cancel();
        rec_token_ = std::make_shared<RequestToken>();
        const auto rt = rec_token_;
        restoreFocusAfterPanelRebuild(tab_recommend_);
        clearPanelOnMain(rec_panel_, tab_recommend_);
        rec_panel_->addView(makeLabel("推荐加载中…"));
        runAsyncResult<CatalogPage>(
            rt,
            []() {
                const std::string url = std::string(SITE_ORIGIN) + "/category/real-drama";
                auto r = fetchText(url);
                if (!r.error.empty()) throw std::runtime_error(r.error);
                return parseCatalogHtml(r.body, "real-drama", 1, url);
            },
            [this, rt](CatalogPage page) {
                if (!rt->alive()) return;
                rec_loaded_ = true;
                restoreFocusAfterPanelRebuild(tab_recommend_);
                clearPanelOnMain(rec_panel_, tab_recommend_);
                if (!page.success) {
                    rec_panel_->addView(makeLabel("推荐失败: " + page.error));
                    auto* retry = makeButton("重试");
                    bindButtonAction(retry, [this]() {
                        restoreFocusAfterPanelRebuild(tab_recommend_);
                        const auto life = ui_life_.snapshot();
                        brls::Threading::sync([life, this]() {
                            if (!UiLifetime::alive(life)) return;
                            rec_loaded_ = false;
                            loadRecommendations();
                        });
                    });
                    rec_panel_->addView(retry);
                    return;
                }
                rec_panel_->addView(makeLabel("热门推荐"));
                int shown = 0;
                for (const auto& item : page.results) {
                    if (item.series_id == series_id_) continue;
                    std::string label = item.series_title;
                    if (item.episode_count > 0) label += " · " + std::to_string(item.episode_count) + "集";
                    auto* row = makeButton(label);
                    bindButtonAction(row, [this, item]() {
                        stopOwnedPlayback(true);
                        PlayerActivity* owner = this;
                        brls::Application::popActivity(
                            brls::TransitionAnimation::NONE,
                            [owner, item]() {
                                delete owner;
                                brls::Threading::sync(
                                    [item]() { openSeriesDetail(item.series_id, item.series_title); });
                            },
                            false);
                    });
                    rec_panel_->addView(row);
                    if (++shown >= 12) break;
                }
                if (shown == 0) rec_panel_->addView(makeLabel("暂无推荐"));
            },
            [this, rt](const std::string& e) {
                if (!rt->alive()) return;
                restoreFocusAfterPanelRebuild(tab_recommend_);
                clearPanelOnMain(rec_panel_, tab_recommend_);
                rec_panel_->addView(makeLabel("推荐加载失败: " + e));
            });
    }

    static const char* speedCaptionForIndex(int idx) {
        static const char* kLabels[] = {"0.75x", "1.0x", "1.25x", "1.5x"};
        return kLabels[idx % 4];
    }

    void updateSpeedButtonLabel() {
        if (speed_btn_) speed_btn_->setCaption(speedCaptionForIndex(speed_idx_));
    }

    void cycleSpeed() {
        static const double speeds[] = {0.75, 1.0, 1.25, 1.5};
        speed_idx_ = (speed_idx_ + 1) % 4;
        MPVCore::instance().setSpeed(speeds[speed_idx_]);
        updateSpeedButtonLabel();
    }

    void updatePlayButtonLabel() {
        if (!play_btn_ || !player_) return;
        const bool paused = !player_->isPlaying() || player_->isPaused();
        play_btn_->setIcon(paused ? utf8(PLAY) : utf8(PAUSE));
        play_btn_->setCaption(paused ? "播放" : "暂停");
    }

    void updateMuteButtonLabel() {
        if (!mute_btn_ || !player_) return;
        mute_btn_->setIcon(player_->muted() ? utf8(VOLUME_OFF) : utf8(VOLUME_UP));
        mute_btn_->setCaption(player_->muted() ? "静音" : "音量");
    }

    void updateFullscreenButtonLabel() {
        if (!fs_btn_) return;
        fs_btn_->setIcon(fullscreen_ ? utf8(FULLSCREEN_EXIT) : utf8(FULLSCREEN));
        fs_btn_->setCaption(fullscreen_ ? "退出" : "全屏");
    }

    void cancelPendingOverlayDelayOnly() {
        if (overlay_delay_id_ != 0) {
            brls::Threading::cancelDelay(overlay_delay_id_);
            overlay_delay_id_ = 0;
        }
    }

    void cancelOverlayAutoHide() {
        overlay_runtime_.timer.onCancelDelay();
        cancelPendingOverlayDelayOnly();
    }

    bool overlayCanAutoHide() const {
        if (!player_) return false;
        return overlay_runtime_.allowsAutoHide(fullscreen_, fullscreen_overlay_visible_, player_->isPlaying(),
                                               player_->isPaused(), seek_slider_ && seek_slider_->isDragging(),
                                               playback_error_);
    }

    void scheduleOverlayHideDelay() {
        const int64_t now = overlayClockMs();
        if (!overlay_runtime_.timer.tryArmDelay(now, fullscreen_, fullscreen_overlay_visible_, player_->isPlaying(),
                                                player_->isPaused(), seek_slider_ && seek_slider_->isDragging(),
                                                playback_error_, overlay_runtime_.menu_hold,
                                                overlay_runtime_.activity_foreground))
            return;
        if (overlay_delay_id_ != 0) return;
        const auto life = ui_life_.snapshot();
        const uint64_t gen = overlay_runtime_.timer.armed_generation;
        const int64_t deadline = overlay_runtime_.timer.hide_deadline_ms;
        const int delay_ms = static_cast<int>(std::max<int64_t>(1, deadline - now));
        overlay_delay_id_ = brls::Threading::delay(delay_ms, [life, gen, this]() {
            if (!UiLifetime::alive(life)) return;
            if (overlay_runtime_.timer.staleCallback(gen)) return;
            overlay_delay_id_ = 0;
            brls::Threading::sync([life, gen, this]() {
                if (!UiLifetime::alive(life)) return;
                if (overlay_runtime_.timer.staleCallback(gen)) return;
                const int64_t now = overlayClockMs();
                if (!overlay_runtime_.timer.shouldFireHide(now, gen)) {
                    scheduleOverlayHideDelay();
                    return;
                }
                if (!overlayCanAutoHide()) return;
                overlay_runtime_.timer.onHideFired();
                setFullscreenOverlayVisible(false);
            });
        });
    }

    void queueOverlayHideIfDue() {
        if (!fullscreen_ || !fullscreen_overlay_visible_) return;
        const int64_t now = overlayClockMs();
        const uint64_t gen = overlay_runtime_.timer.armed_generation;
        if (!overlay_runtime_.timer.shouldFireHide(now, gen)) return;
        const auto life = ui_life_.snapshot();
        brls::Threading::sync([life, gen, this]() {
            if (!UiLifetime::alive(life)) return;
            if (overlay_runtime_.timer.staleCallback(gen)) return;
            if (!overlay_runtime_.timer.shouldFireHide(overlayClockMs(), gen)) return;
            if (!overlayCanAutoHide()) return;
            overlay_runtime_.timer.onHideFired();
            cancelOverlayAutoHide();
            setFullscreenOverlayVisible(false);
        });
    }

    void refreshOverlayIdleDeadline() {
        if (!fullscreen_ || !fullscreen_overlay_visible_) return;
        if (!overlayCanAutoHide()) return;
        cancelPendingOverlayDelayOnly();
        overlay_runtime_.timer.onUserInteraction(overlayClockMs());
        scheduleOverlayHideDelay();
    }

    void bumpOverlayInteraction() {
        if (fullscreen_ && !fullscreen_overlay_visible_) {
            setFullscreenOverlayVisible(true);
            return;
        }
        if (overlayCanAutoHide()) refreshOverlayIdleDeadline();
    }

    void toggleFullscreenOverlayDeferred() {
        const auto life = ui_life_.snapshot();
        brls::Threading::sync([life, this]() {
            if (!UiLifetime::alive(life)) return;
            setFullscreenOverlayVisible(!fullscreen_overlay_visible_);
        });
    }

    void emitOverlayTelemetry(bool visible) {
        if (!root_ || !player_) return;
        telemetryEvent(TelemetryLevel::Info, "player", "fullscreen_overlay",
                       {{"visible", visible ? "1" : "0"},
                        {"video_w", std::to_string(static_cast<int>(player_->getWidth()))},
                        {"video_h", std::to_string(static_cast<int>(player_->getHeight()))},
                        {"root_w", std::to_string(static_cast<int>(root_->getWidth()))},
                        {"root_h", std::to_string(static_cast<int>(root_->getHeight()))}});
    }

    void cancelPendingSeek() { seek_ctrl_.cancelPending(); }

    void beginEpisodeSwitch() {
        playback_.onStop(playback_.generation());
        cancelPendingSeek();
        seek_ctrl_.setDurationKnown(false, 0);
        social_token_->cancel();
        play_html_.clear();
        if (comment_panel_) {
            clearPanelOnMain(comment_panel_, tab_comments_);
            comment_panel_->addView(makeLabel("切换分集中…"));
        }
    }

    void applyEpisodeTarget(const EpisodeNavTarget& target) {
        index_ = target.vid_index;
        vid_ = target.vid;
        beginEpisodeSwitch();
        telemetryEvent(TelemetryLevel::Info, "player", "episode_changed",
                       {{"series_id", series_id_}, {"episode", std::to_string(index_)}});
        title_label_->setText(title_ + " · 第" + std::to_string(index_) + "集");
        populateEpisodePanel(true);
        if (globalPlaybackOwners().owns(playback_owner_token_)) player_->stop();
        resolvePlayUrl();
    }

    void advanceAfterNaturalEof() {
        const auto nav = findNextPlayableForAuto(detail_.episodes, vid_, index_);
        if (nav.status == EpisodeNavStatus::Ok) {
            telemetryEvent(TelemetryLevel::Info, "player", "auto_next",
                           {{"decision", "next"}, {"episode", std::to_string(nav.target.vid_index)}});
            applyEpisodeTarget(nav.target);
            return;
        }
        telemetryEvent(TelemetryLevel::Info, "player", "auto_next",
                       {{"decision", "end"},
                        {"reason", nav.status == EpisodeNavStatus::AtListEnd ? "last" : "none"}});
        if (status_) {
            if (nav.status == EpisodeNavStatus::AtListEnd)
                status_->setText("已是最后一集");
            else
                status_->setText("没有可播放的下一集");
        }
    }

    void switchEpisode(int delta) {
        if (!detail_loaded_) return;
        if (delta != 0) {
            const auto nav = findPlayableStep(detail_.episodes, vid_, index_, delta);
            if (nav.status != EpisodeNavStatus::Ok) {
                if (status_ && nav.status == EpisodeNavStatus::AtListEnd)
                    status_->setText(delta > 0 ? "已是最后一集" : "已是第一集");
                else if (status_ && nav.status == EpisodeNavStatus::NoNextPlayable)
                    status_->setText("没有可播放的下一集");
                else if (status_ && nav.status == EpisodeNavStatus::NoPlayable)
                    status_->setText("该集暂不可播放");
                return;
            }
            applyEpisodeTarget(nav.target);
            return;
        }
        const auto nav = findPlayableStep(detail_.episodes, vid_, index_, 0);
        if (nav.status != EpisodeNavStatus::Ok) {
            if (status_ && nav.status == EpisodeNavStatus::NoPlayable) status_->setText("该集暂不可播放");
            return;
        }
        applyEpisodeTarget(nav.target);
    }

    void loadDetailAndPlay() {
        populateEpisodePanel(true);
        if (detail_loaded_) {
            title_label_->setText(title_ + " · 第" + std::to_string(index_) + "集");
            resolvePlayUrl();
            return;
        }
        const std::string url = std::string(SITE_ORIGIN) + "/player/" + series_id_;
        runAsyncResult<SeriesDetail>(
            token_,
            [url, sid = series_id_]() {
                auto r = fetchText(url);
                if (r.error.empty()) return parseEpisodeListFromHtml(r.body, sid);
                throw std::runtime_error(r.error);
            },
            [this](SeriesDetail detail) {
                detail_ = std::move(detail);
                detail_loaded_ = true;
                if (episode_total_ <= 0) episode_total_ = detail_.total;
                if (title_.empty()) title_ = detail_.series_title;
                populateEpisodePanel(true);
                resolvePlayUrl();
            },
            [this](const std::string& e) { status_->setText("错误: " + e); });
    }

    void applyPlayerChromeFocus() {
        const auto target = playerChromeFocusTarget(fullscreen_, fullscreen_overlay_visible_);
        if (target == PlayerChromeFocusTarget::PlayerSurface && player_) {
            player_->setFocusable(true);
            brls::Application::giveFocus(player_);
            return;
        }
        if (player_) player_->setFocusable(false);
        if (focus_play_) brls::Application::giveFocus(focus_play_);
    }

    void setFullscreen(bool on) {
        if (on) {
            cancelPendingSeek();
            restore_focus_ = focus_play_;
        } else {
            cancelOverlayAutoHide();
            fullscreen_overlay_visible_ = true;
        }
        fullscreen_ = on;
        if (on) fullscreen_overlay_visible_ = true;
        layout_mode_ = -1;
        if (!side_panel_ || !transport_ || !title_label_ || !status_ || !frame_) return;
        side_panel_->setVisibility(on ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
        title_label_->setVisibility(on ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
        status_->setVisibility(on ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
        transport_->setBackgroundColor(on ? theme::transportDark() : nvgRGBA(0, 0, 0, 0));
        applyTransportChromeStyle();
        transport_->setVisibility(brls::Visibility::VISIBLE);
        fullscreen_status_->setVisibility(on && fullscreen_overlay_visible_ ? brls::Visibility::VISIBLE
                                                                            : brls::Visibility::GONE);
        fullscreen_status_->setFullscreenOverlayStyle(on && fullscreen_overlay_visible_);
        player_->setImmersive(on);
        frame_->setHeaderVisibility(on ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
        frame_->setFooterVisibility(on ? brls::Visibility::GONE : brls::Visibility::VISIBLE);
        updateFullscreenButtonLabel();
        applyResponsiveLayout(root_->getWidth(), root_->getHeight());
        telemetryEvent(TelemetryLevel::Info, "player", "fullscreen", {{"on", on ? "1" : "0"}});
        if (on) {
            applyPlayerChromeFocus();
            overlay_runtime_.timer.onUserInteraction(overlayClockMs());
            scheduleOverlayHideDelay();
        } else if (restore_focus_) {
            brls::Application::giveFocus(restore_focus_);
        }
        emitOverlayTelemetry(fullscreen_overlay_visible_);
    }

    void setFullscreenOverlayVisible(bool visible) {
        if (!fullscreen_ || !transport_ || !player_) return;
        cancelOverlayAutoHide();
        fullscreen_overlay_visible_ = visible;
        transport_->setBackgroundColor(theme::transportDark());
        applyTransportChromeStyle();
        transport_->setVisibility(visible ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
        fullscreen_status_->setVisibility(visible ? brls::Visibility::VISIBLE : brls::Visibility::GONE);
        fullscreen_status_->setFullscreenOverlayStyle(visible);
        applyPlayerChromeFocus();
        layout_mode_ = -1;
        applyResponsiveLayout(root_->getWidth(), root_->getHeight());
        emitOverlayTelemetry(visible);
        if (visible) refreshOverlayIdleDeadline();
    }

    void resolvePlayUrl() {
        token_->cancel();
        token_ = std::make_shared<RequestToken>();
        const auto token = token_;
        const uint64_t gen = playback_.beginResolve();
        requested_gen_ = gen;
        cancelPendingSeek();
        seek_ctrl_.setDurationKnown(false, 0);
        status_->setText("获取播放地址…");
        const std::string u1 = std::string(SITE_ORIGIN) + "/player/" + series_id_ + "/" + vid_;
        runAsyncResult<PlayResultWithHtml>(
            token,
            [u1, vid = vid_, sid = series_id_]() {
                auto r = fetchText(u1);
                std::optional<PlayResult> play;
                std::string html = r.body;
                if (r.error.empty()) play = parsePlayFromPlayerHtml(html, vid, sid);
                if (!play) {
                    auto r2 = fetchText(std::string(SITE_ORIGIN) + "/player/_/" + vid);
                    html = r2.body;
                    if (r2.error.empty()) play = parsePlayFromPlayerHtml(html, vid, sid);
                }
                if (!play) throw std::runtime_error("无法解析公开播放地址");
                PlayResultWithHtml out;
                out.play = *play;
                out.html = std::move(html);
                return out;
            },
            [this, token, gen](PlayResultWithHtml out) {
                if (!token->alive() || gen != playback_.generation()) return;
                playback_error_ = false;
                play_html_ = std::move(out.html);
                loadCommentsFromCache();
                if (!globalPlaybackOwners().owns(playback_owner_token_))
                    playback_owner_token_ = globalPlaybackOwners().acquire();
                player_->setMedia(out.play.url, out.play.referer, out.play.user_agent);
                player_->play();
                seek_ctrl_.setDurationKnown(false, 0);
                HistoryEntry he;
                he.series_id = series_id_;
                he.series_title = title_;
                he.episode_index = index_;
                he.vid = vid_;
                he.cover = detail_.cover;
                defaultWatchHistory().push(he);
            },
            [this, token, gen](const std::string& e) {
                if (token->alive() && gen == playback_.generation()) {
                    playback_.onError(gen);
                    playback_error_ = true;
                    seek_ctrl_.setDurationKnown(false, 0);
                    status_->setText("错误: " + e);
                    cancelOverlayAutoHide();
                    if (fullscreen_) setFullscreenOverlayVisible(true);
                }
            });
    }

    void stopOwnedPlayback(bool release) {
        if (!player_ || !globalPlaybackOwners().owns(playback_owner_token_)) return;
        player_->stop();
        if (release) {
            globalPlaybackOwners().release(playback_owner_token_);
            playback_owner_token_ = 0;
        }
    }

    std::shared_ptr<RequestToken> token_;
    std::shared_ptr<RequestToken> social_token_;
    std::shared_ptr<RequestToken> rec_token_;
    std::string series_id_, title_, vid_, play_html_;
    int index_{1}, episode_total_{0};
    int rotation_{0};
    int episode_page_{0};
    int speed_idx_{1};
    PlayerPlaybackState playback_;
    uint64_t requested_gen_{0};
    uint64_t mpv_event_gen_{0};
    uint64_t episode_panel_gen_{0};
    uint64_t playback_owner_token_{0};
    UiLifetime ui_life_;
    float layout_w_{0.f};
    float layout_h_{0.f};
    int layout_mode_{-1};
    bool layout_fullscreen_{false};
    bool detail_loaded_{false};
    bool fullscreen_{false};
    bool fullscreen_overlay_visible_{true};
    bool playback_error_{false};
    PlayerOverlayRuntime overlay_runtime_;
    size_t overlay_delay_id_{0};
    int overlay_menu_depth_{0};
    bool overlay_seek_drag_prev_{false};
    float episode_side_inner_w_{0.f};
    uint64_t episode_reflow_gen_{0};
    std::vector<ChromeIconButton*> chrome_buttons_;
    bool auto_next_{true};
    bool rec_loaded_{false};
    SidePanelTab active_tab_{SidePanelTab::Episodes};
    SeriesDetail detail_;
    PlayerSeekController seek_ctrl_;
    brls::Event<MpvEventEnum>::Subscription eof_sub_;
    bool eof_bound_{false};
    brls::View* restore_focus_{nullptr};
    brls::AppletFrame* frame_{nullptr};
    PlayerRootLayout* root_{nullptr};
    brls::Box* left_col_{nullptr};
    brls::Box* side_panel_{nullptr};
    brls::Box* transport_{nullptr};
    brls::Box* controls_{nullptr};
    brls::Box* control_row1_{nullptr};
    brls::Box* control_row2_{nullptr};
    SystemStatusBar* fullscreen_status_{nullptr};
    brls::Box* tab_body_{nullptr};
    brls::ScrollingFrame* ep_scroll_{nullptr};
    brls::Box* ep_pager_{nullptr};
    brls::Box* ep_panel_{nullptr};
    brls::ScrollingFrame* comment_scroll_{nullptr};
    brls::Box* comment_panel_{nullptr};
    brls::ScrollingFrame* rec_scroll_{nullptr};
    brls::Box* rec_panel_{nullptr};
    brls::Button* tab_episodes_{nullptr};
    brls::Button* tab_comments_{nullptr};
    brls::Button* tab_recommend_{nullptr};
    HongguoPlayerView* player_{nullptr};
    HongguoSeekSlider* seek_slider_{nullptr};
    brls::Label* time_elapsed_{nullptr};
    brls::Label* duration_label_{nullptr};
    brls::Label* title_label_{nullptr};
    brls::Label* status_{nullptr};
    ChromeIconButton* focus_play_{nullptr};
    ChromeIconButton* play_btn_{nullptr};
    ChromeIconButton* fs_btn_{nullptr};
    ChromeIconButton* more_btn_{nullptr};
    ChromeIconButton* speed_btn_{nullptr};
    ChromeIconButton* mute_btn_{nullptr};
};

void openPlayer(const std::string& series_id, const std::string& series_title, const std::string& vid, int index,
                int total, const SeriesDetail* cached_detail) {
    brls::Application::pushActivity(new PlayerActivity(series_id, series_title, vid, index, total, cached_detail),
                                    brls::TransitionAnimation::NONE);
}

}  // namespace hongguo::ui
