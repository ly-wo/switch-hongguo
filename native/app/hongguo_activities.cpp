#include "hongguo_activities.hpp"

#include "ui/brls_helpers.hpp"
#include "ui/brls_layout.hpp"
#include "ui/layout_diagnostics.hpp"
#include "ui/system_status_bar.hpp"
#include "ui/ui_lifetime.hpp"
#include "ui/ui_theme.hpp"

#include <borealis/core/activity.hpp>
#include <borealis/core/application.hpp>
#include <borealis/views/applet_frame.hpp>
#include <borealis/views/dropdown.hpp>
#include <borealis/views/image.hpp>
#include <borealis/views/scrolling_frame.hpp>
#include <borealis/views/tab_frame.hpp>

#include "hongguo/catalog.hpp"
#include "hongguo/catalog_filters.hpp"
#include "hongguo/orientation_mapping.hpp"
#include "hongguo/screen_orientation_store.hpp"
#include "hongguo/history.hpp"
#include "hongguo/hongguo_web.hpp"
#include "hongguo/http_client.hpp"
#include "hongguo/main_ui_layout.hpp"
#include "hongguo/native_log.hpp"
#include "hongguo/public_social.hpp"
#include "hongguo/search.hpp"
#include "hongguo/telemetry.hpp"
#include "hongguo/url_util.hpp"
#include "hongguo/utf8_util.hpp"

#include <borealis/core/thread.hpp>
#include <borealis/core/touch/tap_gesture.hpp>

#include <algorithm>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

static constexpr int kGridCols = 6;
static constexpr float kPosterW = hongguo::kCatalogPosterWidth;
static constexpr float kEpisodeCellW = 108.f;
static constexpr float kTabSidebarW = hongguo::kMainSidebarWidth;

static void layoutWrapRowBox(brls::Box* box) {
    if (!box) return;
    box->setAxis(brls::Axis::ROW);
    layoutScrollContent(box);
    hongguo::applyYogaWrapRow(box->getYGNode(), hongguo::kFilterChipGap);
}

static float catalogAvailWidth(brls::ScrollingFrame* scroll) {
    if (scroll && scroll->getWidth() > 1.f) return scroll->getWidth();
    return hongguo::catalogPanelFallbackWidth(brls::Application::contentWidth, brls::Application::contentHeight);
}

namespace hongguo::ui {

using namespace hongguo;

static WatchHistory& history() { return defaultWatchHistory(); }

static void stylePage(brls::Box* page) { theme::stylePage(page); }

static void styleLabel(brls::Label* label, bool muted = false) { theme::styleLabel(label, muted); }

static void styleButton(brls::Button* button, bool selected = false) { theme::styleChipButton(button, selected); }

static void openSwkbd(const std::string& header, const std::string& sub, const std::string& initial,
                      std::function<void(std::string)> on_ok) {
    brls::Application::getImeManager()->openForText(
        [on_ok](std::string text) {
            if (on_ok) on_ok(std::move(text));
        },
        header, sub, 320, initial);
}

class ActivityBase : public brls::Activity {
public:
    ActivityBase() : token_(std::make_shared<RequestToken>()) {}
    ~ActivityBase() override { token_->cancel(); }

protected:
    std::shared_ptr<RequestToken> token_;
};

template <typename T>
static void runAsyncResult(const std::shared_ptr<RequestToken>& token, std::function<T()> work,
                           std::function<void(T)> on_ok, std::function<void(const std::string&)> on_err) {
    auto out = std::make_shared<std::optional<T>>();
    auto err = std::make_shared<std::string>();
    runAsync(token, [work, out, err]() {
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

static brls::AppletFrame* wrapWithBack(brls::View* inner, const std::string& title) {
    auto* frame = new brls::AppletFrame(wrapContentWithStatusFooter(inner));
    frame->setTitle(title);
    frame->registerAction("返回", brls::BUTTON_B, [](brls::View*) {
        brls::Application::popActivity();
        return true;
    });
    return frame;
}

void openSeriesDetail(const std::string& series_id, const std::string& title_hint);

static void loadCoverAsync(brls::Image* img, const std::string& cover, const std::shared_ptr<RequestToken>& token) {
    if (!img || cover.empty()) return;
    img->setImageAsync([cover, token](auto emit) {
        fetchTextAsync(cover, token, [emit, token](HttpResponse r) {
            const bool ok = token->alive() && r.error.empty() && !r.body.empty();
            noteCoverLoadResult(ok);
            if (!ok) {
                emit("", 0);
                return;
            }
            emit(r.body, r.body.size());
        }, 20000);
    });
}

class PosterCard : public brls::Box {
public:
    PosterCard(const CatalogItem& item) : Box(brls::Axis::COLUMN) {
        cover_token_ = std::make_shared<RequestToken>();
        setPadding(6);
        setMargins(4, 4, 4, 4);
        setFocusable(true);
        setBackgroundColor(theme::cardBackground());
        setCornerRadius(10);
        setWidth(kPosterW);
        setHeight(kCatalogPosterCardHeight);
        auto* img = new brls::Image();
        img->setHeight(kCatalogPosterImageHeight);
        img->setWidth(kCatalogPosterContentWidth);
        img->setScalingType(brls::ImageScalingType::FILL);
        if (!item.cover.empty()) loadCoverAsync(img, item.cover, cover_token_);
        addView(img);
        std::string bounded_title = utf8TruncateChars(item.series_title, 18);
        if (bounded_title != item.series_title) bounded_title += "…";
        auto* title = makeLabel(bounded_title);
        styleLabel(title);
        title->setFontSize(18.f);
        title->setSingleLine(false);
        title->setWidth(kCatalogPosterContentWidth);
        title->setHeight(kCatalogPosterTitleHeight);
        title->setMaxHeight(kCatalogPosterTitleHeight);
        addView(title);
        std::string meta = item.episode_label;
        if (meta.empty() && item.episode_count > 0) meta = std::to_string(item.episode_count) + "集";
        if (item.rank > 0) meta = "TOP " + std::to_string(item.rank) + (meta.empty() ? "" : " · " + meta);
        if (!meta.empty()) {
            auto* info = makeLabel(meta);
            info->setFontSize(16.f);
            info->setSingleLine(true);
            info->setWidth(kCatalogPosterContentWidth);
            info->setHeight(kCatalogPosterMetaHeight);
            styleLabel(info, true);
            addView(info);
        }
        sid_ = item.series_id;
        title_ = item.series_title;
        registerAction("", brls::BUTTON_A, [this](brls::View*) {
            openSeriesDetail(sid_, title_);
            return true;
        });
        addGestureRecognizer(new brls::TapGestureRecognizer(this, [this]() { openSeriesDetail(sid_, title_); }));
    }

    ~PosterCard() override { cover_token_->cancel(); }

private:
    std::string sid_, title_;
    std::shared_ptr<RequestToken> cover_token_;
};

class CatalogPanel : public brls::Box {
public:
    CatalogPanel(const std::string& category, const std::string& label, const std::string& genre = "",
                 bool ranking = false, CatalogCompletionFilter completion = CatalogCompletionFilter::All)
        : Box(brls::Axis::COLUMN),
          category_(category),
          genre_(ranking ? "" : genre),
          ranking_(ranking),
          completion_(completion) {
        current_page_.setCompletionFilter(completion_);
        request_token_ = std::make_shared<RequestToken>();
        layoutFlexFillRemaining(this);
        setPadding(10);
        stylePage(this);
        auto* toolbar = new brls::Box(brls::Axis::ROW);
        layoutIntrinsicHeight(toolbar);
        status_ = makeLabel(label + " · 第 " + std::to_string(page_) + " 页");
        layoutToolbarLabel(status_);
        auto* prev = makeButton("上一页");
        auto* next = makeButton("下一页");
        refresh_ = makeButton("刷新");
        bindButtonAction(prev, [this]() {
            if (page_ > 1) {
                page_--;
                load();
            }
        });
        bindButtonAction(next, [this]() {
            if (total_pages_ > 0 && page_ >= total_pages_) return;
            page_++;
            load();
        });
        bindButtonAction(refresh_, [this]() { load(); });
        for (auto* button : {prev, next, refresh_}) styleButton(button);
        toolbar->addView(status_);
        toolbar->addView(prev);
        toolbar->addView(next);
        toolbar->addView(refresh_);
        addView(toolbar);
        scroll_ = new brls::ScrollingFrame();
        layoutFlexScrollArea(scroll_);
        grid_ = new brls::Box(brls::Axis::ROW);
        layoutWrapRowBox(grid_);
        grid_->setPadding(4);
        scroll_->setContentView(grid_);
        addView(scroll_);
        load();
    }

    ~CatalogPanel() override { request_token_->cancel(); }

    void setCompletionFilter(CatalogCompletionFilter completion) {
        completion_ = completion;
        current_page_.setCompletionFilter(completion);
        if (has_loaded_page_) renderCurrentPage();
    }

private:
    void renderCurrentPage() {
        if (!grid_ || !has_loaded_page_) return;
        while (!grid_->getChildren().empty()) grid_->removeView(grid_->getChildren().front());
        const auto& page = current_page_.loadedPage();
        const auto visible_items = current_page_.visibleItems();
        status_->setText(category_ + " · 第 " + std::to_string(current_page_.page()) + " 页 · " +
                         std::to_string(visible_items.size()) + "/" + std::to_string(page.results.size()) + " 部");
        (void)catalogAvailWidth(scroll_);
        brls::View* first_poster = nullptr;
        for (const auto& item : visible_items) {
            auto* card = new PosterCard(item);
            if (!first_poster) first_poster = card;
            grid_->addView(card);
        }
        if (visible_items.empty()) grid_->addView(makeLabel("当前页没有符合状态的内容"));
#ifdef DEBUG
        {
            const auto diag_token = request_token_;
            brls::View* home_content = getParent();
            brls::View* panel = this;
            brls::View* scroll = scroll_;
            brls::View* grid = grid_;
            brls::View* poster = first_poster;
            brls::Threading::sync([diag_token, home_content, panel, scroll, grid, poster]() {
                if (!diag_token || !diag_token->alive()) return;
                logCatalogLayoutTree(home_content, panel, scroll, grid, poster);
            });
        }
#endif
    }

    void load() {
        request_token_->cancel();
        request_token_ = std::make_shared<RequestToken>();
        const auto token = request_token_;
        if (refresh_) brls::Application::giveFocus(refresh_);
        status_->setText(category_ + " · 加载中…");
        while (!grid_->getChildren().empty()) grid_->removeView(grid_->getChildren().front());
        std::string url = ranking_ ? (std::string(SITE_ORIGIN) + "/rank/" + category_ +
                                      (page_ > 1 ? "?page=" + std::to_string(page_) : ""))
                                   : (std::string(SITE_ORIGIN) + "/category/" + category_ +
                                      (genre_.empty() ? "" : "/" + genre_) +
                                      (page_ > 1 ? "?page=" + std::to_string(page_) : ""));
        const std::string cat = category_;
        const int pg = page_;
        const bool ranking = ranking_;
        runAsyncResult<CatalogPage>(
            token,
            [url, cat, pg, ranking]() {
                auto r = fetchText(url);
                if (!r.error.empty()) throw std::runtime_error(r.error);
                if (ranking) return parseRankHtml(r.body, cat, pg, url);
                return parseCatalogHtml(r.body, cat, pg, url);
            },
            [this, token, cat](CatalogPage page) {
                if (!token->alive()) return;
                if (!page.success) {
                    status_->setText("错误: " + page.error);
                    telemetryEvent(TelemetryLevel::Error, "catalog", "parse_failed", {{"category", cat}});
#ifdef DEBUG
                    nativeLog("catalog: category=" + cat + " parse failed: " + page.error);
#endif
                    return;
                }
                if (page.unsupported) {
                    status_->setText(page.empty_message);
                    return;
                }
                if (page.total_pages > 0) total_pages_ = page.total_pages;
                if (page.page > 0) page_ = page.page;
                telemetryEvent(TelemetryLevel::Info, "catalog", "loaded",
                               {{"category", cat},
                                {"page", std::to_string(page_)},
                                {"items", std::to_string(page.results.size())},
                                {"total_pages", std::to_string(page.total_pages)}});
#ifdef DEBUG
                nativeLog("catalog: category=" + cat + " page=" + std::to_string(page_) + " items=" +
                          std::to_string(page.results.size()) + " total_pages=" + std::to_string(page.total_pages));
#endif
                current_page_.setLoadedPage(std::move(page));
                has_loaded_page_ = true;
                renderCurrentPage();
            },
            [this, token, cat](const std::string& e) {
                if (token->alive()) status_->setText("错误: " + e);
                if (token->alive())
                    telemetryEvent(TelemetryLevel::Error, "catalog", "load_failed", {{"category", cat}});
#ifdef DEBUG
                if (token->alive()) nativeLog("catalog: category=" + cat + " request error: " + e);
#endif
            });
    }

    std::shared_ptr<RequestToken> request_token_;
    std::string category_;
    std::string genre_;
    bool ranking_{false};
    CatalogCompletionFilter completion_{CatalogCompletionFilter::All};
    CatalogCurrentPageState current_page_;
    bool has_loaded_page_{false};
    int page_{1};
    int total_pages_{0};
    brls::Label* status_{nullptr};
    brls::Box* grid_{nullptr};
    brls::ScrollingFrame* scroll_{nullptr};
    brls::Button* refresh_{nullptr};
};

class GenrePickerActivity : public brls::Activity {
public:
    explicit GenrePickerActivity(std::function<void(std::string, std::string)> on_pick)
        : on_pick_(std::move(on_pick)) {}

    brls::View* createContentView() override {
        auto* scroll = new brls::ScrollingFrame();
        layoutFlexScrollArea(scroll);
        auto* col = new brls::Box(brls::Axis::COLUMN);
        layoutScrollContent(col);
        stylePage(col);
        brls::Box* row = nullptr;
        int cell = 0;
        for (const auto& g : catalogGenreOptions()) {
            if (cell % 5 == 0) {
                row = new brls::Box(brls::Axis::ROW);
                layoutScrollContent(row);
                col->addView(row);
            }
            auto* b = makeButton(g.label);
            b->setGrow(1.f);
            b->setMinWidth(112.f);
            b->setMinHeight(48.f);
            styleButton(b);
            bindButtonAction(b, [this, g]() {
                if (on_pick_) on_pick_(g.slug, g.label);
                brls::Application::popActivity();
            });
            row->addView(b);
            cell++;
        }
        scroll->setContentView(col);
        return wrapWithBack(scroll, "全部题材");
    }

private:
    std::function<void(std::string, std::string)> on_pick_;
};

class HomeTab : public brls::Box {
public:
    explicit HomeTab(std::function<void()> open_search = {}) : Box(brls::Axis::COLUMN), open_search_(std::move(open_search)) {
        layoutFlexFillRemaining(this);
        setPadding(8);
        stylePage(this);
        auto* top = new brls::Box(brls::Axis::ROW);
        layoutIntrinsicHeight(top);
        auto* heading = makeHeader("红果短剧");
        heading->setGrow(1.f);
        top->addView(heading);
        search_action_ = makeButton("搜索");
        styleButton(search_action_, true);
        bindButtonAction(search_action_, [this]() {
            if (open_search_) open_search_();
        });
        top->addView(search_action_);
        addView(top);

        history().reload();
        const auto recent = history().list();
        if (!recent.empty()) {
            const auto item = recent.front();
            auto* resume = makeButton("继续观看 · " + item.series_title + " 第" +
                                      std::to_string(item.episode_index) + "集");
            styleButton(resume, true);
            bindButtonAction(resume, [item]() {
                openPlayer(item.series_id, item.series_title, item.vid, item.episode_index, item.episode_index, nullptr);
            });
            addView(resume);
        }

        auto* cats = new brls::Box(brls::Axis::ROW);
        layoutIntrinsicHeight(cats);
        for (const auto& [slug, label] :
             std::vector<std::pair<std::string, std::string>>{{"real-drama", "真人剧"},
                                                              {"comic-drama", "漫剧"},
                                                              {"ai-drama", "AI剧"},
                                                              {"comic", "漫画"}}) {
            auto* b = makeButton(label);
            styleButton(b, slug == category_);
            if (!stable_focus_) stable_focus_ = b;
            category_buttons_.push_back({b, slug});
            bindButtonAction(b, [this, slug, label]() {
                category_ = slug;
                category_label_ = label;
                ranking_ = false;
                showSelection();
            });
            cats->addView(b);
        }
        addView(cats);
        auto* ranks = new brls::Box(brls::Axis::ROW);
        layoutWrapRowBox(ranks);
        layoutIntrinsicHeight(ranks);
        const std::vector<std::pair<std::string, std::string>> rank_defs{
            {"hot-drama", "综合热播榜"},
            {"hot-real-drama", "真人热播榜"},
            {"hot-comic-drama", "漫剧热播榜"},
            {"hot-ai-drama", "AI热播榜"},
        };
        for (const auto& [slug, label] : rank_defs) {
            auto* b = makeButton(label);
            styleButton(b);
            b->setShrink(1.f);
            b->setMinWidth(hongguo::kRankChipMinWidth);
            ranking_buttons_.push_back({b, slug});
            bindButtonAction(b, [this, slug, label]() {
                category_ = slug;
                category_label_ = label;
                ranking_ = true;
                genre_.clear();
                genre_label_ = "全部题材";
                setGenreEnabled(false);
                showSelection();
            });
            ranks->addView(b);
        }
        addView(ranks);
        auto* chips = new brls::Box(brls::Axis::ROW);
        layoutWrapRowBox(chips);
        layoutIntrinsicHeight(chips);
        const auto& genres = catalogGenreOptions();
        for (size_t i = 0; i < genres.size() && i < 5; ++i) {
            auto* g = makeButton(genres[i].label);
            styleButton(g, i == 0);
            g->setShrink(1.f);
            g->setMinWidth(hongguo::kFilterChipMinWidth);
            bindButtonAction(g, [this, slug = genres[i].slug, label = genres[i].label]() {
                if (ranking_) return;
                genre_ = slug;
                genre_label_ = label;
                showSelection();
            });
            common_genre_buttons_.push_back({g, genres[i].slug});
            genre_buttons_.push_back(g);
            chips->addView(g);
        }
        all_genres_ = makeButton("全部题材");
        styleButton(all_genres_);
        all_genres_->setShrink(1.f);
        all_genres_->setMinWidth(hongguo::kFilterChipMinWidth);
        bindButtonAction(all_genres_, [this]() { openGenrePicker(); });
        genre_buttons_.push_back(all_genres_);
        chips->addView(all_genres_);
        status_filter_ = makeButton("状态 · 全部");
        styleButton(status_filter_);
        status_filter_->setShrink(1.f);
        status_filter_->setMinWidth(hongguo::kFilterChipMinWidth);
        bindButtonAction(status_filter_, [this]() { openStatusPicker(); });
        chips->addView(status_filter_);
        addView(chips);
        auto* filter_note = makeLabel("状态仅筛选当前页；未知状态只显示在“全部”");
        filter_note->setFontSize(17.f);
        styleLabel(filter_note, true);
        addView(filter_note);
        content_ = new brls::Box(brls::Axis::COLUMN);
        content_->setPadding(4);
        layoutFlexFillRemaining(content_);
        addView(content_);
        showSelection();
    }

private:
    void showSelection() {
        updateSelectionStyles();
        while (!content_->getChildren().empty()) content_->removeView(content_->getChildren().front());
        std::string label = category_label_;
        if (!ranking_ && !genre_.empty()) label += " · " + genre_label_;
        catalog_panel_ = new CatalogPanel(category_, label, genre_, ranking_, completion_);
        content_->addView(catalog_panel_);
        setGenreEnabled(!ranking_);
    }

    void updateSelectionStyles() {
        for (const auto& entry : category_buttons_)
            styleButton(entry.first, !ranking_ && entry.second == category_);
        for (const auto& entry : ranking_buttons_)
            styleButton(entry.first, ranking_ && entry.second == category_);
        bool common_genre_selected = false;
        for (const auto& entry : common_genre_buttons_) {
            const bool selected = !ranking_ && entry.second == genre_;
            styleButton(entry.first, selected);
            common_genre_selected = common_genre_selected || selected;
        }
        if (all_genres_) {
            all_genres_->setText(genre_.empty() ? "全部题材" : "题材 · " + genre_label_);
            styleButton(all_genres_, !ranking_ && !genre_.empty() && !common_genre_selected);
        }
        if (status_filter_) styleButton(status_filter_, completion_ != CatalogCompletionFilter::All);
    }

    void setGenreEnabled(bool enabled) {
        for (auto* button : genre_buttons_)
            if (button) button->setState(enabled ? brls::ButtonState::ENABLED : brls::ButtonState::DISABLED);
    }

    void openGenrePicker() {
        if (ranking_) return;
        brls::Application::pushActivity(new GenrePickerActivity([this](std::string slug, std::string label) {
            genre_ = std::move(slug);
            genre_label_ = std::move(label);
            showSelection();
        }));
    }

    void openStatusPicker() {
        const auto& labels = catalogCompletionOptions();
        std::vector<std::string> options;
        for (const char* label : labels) options.emplace_back(label);
        int selected_index = 0;
        if (completion_ == CatalogCompletionFilter::Completed)
            selected_index = 1;
        else if (completion_ == CatalogCompletionFilter::Ongoing)
            selected_index = 2;
        auto* dropdown = new brls::Dropdown(
            "完结状态", options,
            [this](int selected) {
                if (selected < 0) return;
                completion_ = selected == 1 ? CatalogCompletionFilter::Completed
                                              : selected == 2 ? CatalogCompletionFilter::Ongoing
                                                              : CatalogCompletionFilter::All;
                status_filter_->setText(std::string("状态 · ") + catalogCompletionLabel(completion_));
                updateSelectionStyles();
                if (catalog_panel_) catalog_panel_->setCompletionFilter(completion_);
            },
            selected_index);
        brls::Application::pushActivity(new brls::Activity(dropdown));
    }

    std::function<void()> open_search_;
    std::string category_{"real-drama"};
    std::string category_label_{"真人剧"};
    std::string genre_;
    std::string genre_label_{"全部题材"};
    bool ranking_{false};
    CatalogCompletionFilter completion_{CatalogCompletionFilter::All};
    brls::Box* content_{nullptr};
    brls::View* stable_focus_{nullptr};
    brls::Button* search_action_{nullptr};
    brls::Button* all_genres_{nullptr};
    brls::Button* status_filter_{nullptr};
    CatalogPanel* catalog_panel_{nullptr};
    std::vector<std::pair<brls::Button*, std::string>> category_buttons_;
    std::vector<std::pair<brls::Button*, std::string>> ranking_buttons_;
    std::vector<std::pair<brls::Button*, std::string>> common_genre_buttons_;
    std::vector<brls::Button*> genre_buttons_;
};

class SearchTab : public brls::Box {
public:
    SearchTab() : Box(brls::Axis::COLUMN) {
        request_token_ = std::make_shared<RequestToken>();
        layoutFlexFillRemaining(this);
        setPadding(10);
        stylePage(this);
        status_ = makeLabel("输入关键词搜索剧名");
        styleLabel(status_, true);
        auto* searchBtn = makeButton("打开键盘搜索");
        auto* clearBtn = makeButton("清除");
        styleButton(searchBtn, true);
        styleButton(clearBtn);
        bindButtonAction(searchBtn, [this]() {
            openSwkbd("搜索", "剧名关键词", last_query_, [this](std::string q) {
                last_query_ = q;
                query_->setText(q.empty() ? "尚未输入" : q);
                if (q.empty()) return;
                doSearch(q);
            });
        });
        bindButtonAction(clearBtn, [this]() {
            request_token_->cancel();
            last_query_.clear();
            query_->setText("尚未输入");
            status_->setText("输入关键词搜索剧名");
            while (!grid_->getChildren().empty()) grid_->removeView(grid_->getChildren().front());
        });
        auto* heading = makeHeader("搜索");
        addView(heading);
        auto* input = new brls::Box(brls::Axis::ROW);
        layoutIntrinsicHeight(input);
        query_ = makeLabel("尚未输入");
        styleLabel(query_);
        query_->setGrow(1.f);
        input->addView(query_);
        input->addView(searchBtn);
        input->addView(clearBtn);
        addView(input);
        addView(status_);
        scroll_ = new brls::ScrollingFrame();
        layoutFlexScrollArea(scroll_);
        grid_ = new brls::Box(brls::Axis::ROW);
        layoutWrapRowBox(grid_);
        scroll_->setContentView(grid_);
        addView(scroll_);
    }

    ~SearchTab() override { request_token_->cancel(); }

private:
    void doSearch(const std::string& q) {
        request_token_->cancel();
        request_token_ = std::make_shared<RequestToken>();
        const auto token = request_token_;
        status_->setText("搜索中…");
        while (!grid_->getChildren().empty()) grid_->removeView(grid_->getChildren().front());
        const std::string url = std::string(SITE_ORIGIN) + "/search/" + urlEncodePathSegment(q);
        telemetryEvent(TelemetryLevel::Info, "search", "started");
        runAsyncResult<CatalogPage>(
            token,
            [url]() {
                auto r = fetchText(url);
                if (!r.error.empty()) throw std::runtime_error(r.error);
                return parseSearchHtml(r.body, url);
            },
            [this, token](CatalogPage page) {
                if (!token->alive()) return;
                if (!page.success) {
                    status_->setText("错误: " + page.error);
                    telemetryEvent(TelemetryLevel::Error, "search", "parse_failed");
                    return;
                }
                telemetryEvent(TelemetryLevel::Info, "search", "loaded",
                               {{"items", std::to_string(page.results.size())}});
                status_->setText("找到 " + std::to_string(page.results.size()) + " 部");
                (void)catalogAvailWidth(scroll_);
                for (const auto& item : page.results) grid_->addView(new PosterCard(item));
            },
            [this, token](const std::string& e) {
                if (token->alive()) status_->setText("错误: " + e);
                if (token->alive()) telemetryEvent(TelemetryLevel::Error, "search", "load_failed");
            });
    }

    std::shared_ptr<RequestToken> request_token_;
    std::string last_query_;
    brls::Label* status_{nullptr};
    brls::Label* query_{nullptr};
    brls::ScrollingFrame* scroll_{nullptr};
    brls::Box* grid_{nullptr};
};

class IdTab : public brls::Box {
public:
    IdTab() : Box(brls::Axis::COLUMN) {
        layoutFlexFillRemaining(this);
        setPadding(10);
        stylePage(this);
        status_ = makeLabel("输入剧集 ID 或分享链接");
        styleLabel(status_, true);
        auto* btn = makeButton("打开键盘输入");
        auto* clear = makeButton("清除");
        styleButton(btn, true);
        styleButton(clear);
        bindButtonAction(btn, [this]() {
            openSwkbd("剧集 ID", "数字 ID 或 hongguoduanju.com 链接", input_, [this](std::string raw) {
                input_ = raw;
                try {
                    const std::string sid = resolveSeriesIdInput(raw);
                    status_->setText("打开: " + sid);
                    openSeriesDetail(sid, "");
                } catch (const std::exception& e) {
                    status_->setText(std::string("无效: ") + e.what());
                }
            });
        });
        bindButtonAction(clear, [this]() {
            input_.clear();
            status_->setText("输入剧集 ID 或分享链接");
        });
        auto* heading = makeHeader("按 ID / 链接");
        addView(heading);
        addView(btn);
        addView(clear);
        addView(status_);
    }

private:
    brls::Label* status_{nullptr};
    std::string input_;
};

class HistoryTab : public brls::Box {
public:
    HistoryTab() : Box(brls::Axis::COLUMN) {
        cover_token_ = std::make_shared<RequestToken>();
        layoutFlexFillRemaining(this);
        setPadding(10);
        stylePage(this);
        auto* heading = makeHeader("观看历史");
        addView(heading);
        status_ = makeLabel("");
        auto* refresh = makeButton("刷新");
        styleButton(refresh);
        bindButtonAction(refresh, [this]() { reloadList(); });
        addView(refresh);
        addView(status_);
        auto* scroll = new brls::ScrollingFrame();
        layoutFlexScrollArea(scroll);
        list_ = new brls::Box(brls::Axis::COLUMN);
        layoutScrollContent(list_);
        scroll->setContentView(list_);
        addView(scroll);
        reloadList();
    }
    ~HistoryTab() override { cover_token_->cancel(); }

private:
    void reloadList() {
        history().reload();
        while (!list_->getChildren().empty()) list_->removeView(list_->getChildren().front());
        const auto entries = history().list();
        status_->setText(entries.empty() ? "暂无历史" : std::to_string(entries.size()) + " 条记录");
        for (const auto& e : entries) {
            auto* card = new brls::Box(brls::Axis::ROW);
            layoutScrollContent(card);
            card->setPadding(6);
            card->setBackgroundColor(theme::cardBackground());
            card->setCornerRadius(8.f);
            if (!e.cover.empty()) {
                auto* cover = new brls::Image();
                cover->setWidth(72.f);
                cover->setHeight(96.f);
                cover->setScalingType(brls::ImageScalingType::FILL);
                loadCoverAsync(cover, e.cover, cover_token_);
                card->addView(cover);
            }
            auto* cell = makeButton("继续观看 · " + e.series_title + " · 第" +
                                    std::to_string(e.episode_index) + "集");
            styleButton(cell, true);
            cell->setGrow(1.f);
            const std::string sid = e.series_id;
            const std::string vid = e.vid;
            const int idx = e.episode_index;
            bindButtonAction(cell, [sid, vid, idx, title = e.series_title]() {
                openPlayer(sid, title, vid, idx, idx, nullptr);
            });
            card->addView(cell);
            list_->addView(card);
        }
    }

    brls::Label* status_{nullptr};
    brls::Box* list_{nullptr};
    std::shared_ptr<RequestToken> cover_token_;
};

class MainRootLayout : public brls::Box {
public:
    MainRootLayout() : Box(brls::Axis::ROW) {}
    void bindShell(brls::View* sidebar, brls::View* content) {
        sidebar_ = sidebar;
        content_ = content;
    }
    void setOnPortraitChanged(std::function<void(bool)> fn) { on_portrait_changed_ = std::move(fn); }
    void onLayout() override {
        Box::onLayout();
        const float w = getWidth();
        const float h = getHeight();
        const bool portrait = hongguo::isPortraitLogicalLayout(w, h);
        if (sidebar_ && content_ &&
            (portrait != shell_portrait_ || w != shell_w_ || h != shell_h_)) {
            shell_w_ = w;
            shell_h_ = h;
            shell_portrait_ = portrait;
            applyMainShellYoga({getYGNode(), sidebar_->getYGNode(), content_->getYGNode()}, w, h);
        }
        if (portrait != last_portrait_) {
            last_portrait_ = portrait;
            if (on_portrait_changed_) on_portrait_changed_(portrait);
        }
    }

private:
    brls::View* sidebar_{nullptr};
    brls::View* content_{nullptr};
    bool last_portrait_{false};
    bool shell_portrait_{false};
    float shell_w_{-1.f};
    float shell_h_{-1.f};
    std::function<void(bool)> on_portrait_changed_;
};

class DetailBodyLayout : public brls::Box {
public:
    DetailBodyLayout() : Box(brls::Axis::ROW) {}
    void bindParts(brls::View* episodes, brls::View* recommendations) {
        episodes_ = episodes;
        recommendations_ = recommendations;
        syncDetailBodyYoga();
    }
    void onLayout() override {
        const bool portrait =
            hongguo::isPortraitLogicalLayout(brls::Application::contentWidth, brls::Application::contentHeight);
        if (portrait != body_portrait_) syncDetailBodyYoga();
        Box::onLayout();
    }

private:
    void syncDetailBodyYoga() {
        if (!recommendations_) return;
        const bool portrait =
            hongguo::isPortraitLogicalLayout(brls::Application::contentWidth, brls::Application::contentHeight);
        body_portrait_ = portrait;
        hongguo::applyDetailBodyYoga(getYGNode(), recommendations_->getYGNode(), portrait);
    }

    brls::View* episodes_{nullptr};
    brls::View* recommendations_{nullptr};
    bool body_portrait_{false};
};

class MainActivity : public brls::Activity {
public:
    brls::View* createContentView() override {
        auto* root = new MainRootLayout();
        layoutFillWindow(root);
        stylePage(root);
        nav_ = new brls::Box(brls::Axis::COLUMN);
        auto* nav = nav_;
        nav->setGrow(0.f);
        nav->setShrink(0.f);
        nav->setPadding(12);
        nav->setBackgroundColor(nvgRGBA(255, 244, 241, 255));
        auto* brand = makeLabel("红果");
        brand->setFontSize(30.f);
        brand->setTextColor(theme::coral());
        nav->addView(brand);
        const std::vector<std::string> labels{"首页", "搜索", "观看历史", "ID / 链接"};
        for (size_t i = 0; i < labels.size(); ++i) {
            auto* button = makeButton(labels[i]);
            styleButton(button, i == 0);
            button->setMinHeight(54.f);
            bindButtonAction(button, [this, i]() { showPage(static_cast<int>(i)); });
            nav_buttons_.push_back(button);
            nav->addView(button);
        }
        auto* orientation = makeButton("屏幕方向");
        styleButton(orientation);
        orientation->setMinHeight(54.f);
        bindButtonAction(orientation, []() { pushScreenOrientationPicker(); });
        orientation_button_ = orientation;
        nav->addView(orientation);
        root->addView(nav);
        content_ = new brls::Box(brls::Axis::COLUMN);
        layoutFlexFillRemaining(content_);
        stylePage(content_);
        root->addView(content_);
        root->bindShell(nav, content_);
        root->setOnPortraitChanged([this](bool portrait) { applyMainNavButtonStyles(portrait); });
        showPage(0);

        auto* frame = new brls::AppletFrame(wrapContentWithStatusFooter(root));
        frame->setTitle("红果短剧");
        // Home already has its own compact title/action row. Keeping the
        // 88px AppletFrame header would duplicate the title and hide posters.
        frame->setHeaderVisibility(brls::Visibility::GONE);
        applyMainNavButtonStyles(
            hongguo::isPortraitLogicalLayout(brls::Application::contentWidth, brls::Application::contentHeight));
        return frame;
    }

private:
    void applyMainNavButtonStyles(bool portrait) {
        std::vector<YGNodeRef> button_nodes;
        for (auto* button : nav_buttons_) {
            if (button) button_nodes.push_back(button->getYGNode());
        }
        applyMainNavButtonYoga(
            button_nodes, orientation_button_ ? orientation_button_->getYGNode() : nullptr, portrait);
    }

    void showPage(int page) {
        if (!content_ || page < 0 || page > 3) return;
        if (!content_->getChildren().empty() && active_page_ == page) return;
        if (page < static_cast<int>(nav_buttons_.size())) brls::Application::giveFocus(nav_buttons_[page]);
        while (!content_->getChildren().empty()) content_->removeView(content_->getChildren().front());
        for (size_t i = 0; i < nav_buttons_.size(); ++i) styleButton(nav_buttons_[i], static_cast<int>(i) == page);
        active_page_ = page;
        switch (page) {
            case 0:
                content_->addView(new HomeTab([this]() { showPage(1); }));
                break;
            case 1:
                content_->addView(new SearchTab());
                break;
            case 2:
                content_->addView(new HistoryTab());
                break;
            case 3:
                content_->addView(new IdTab());
                break;
        }
    }

    int active_page_{-1};
    brls::Box* content_{nullptr};
    brls::Box* nav_{nullptr};
    brls::Button* orientation_button_{nullptr};
    std::vector<brls::Button*> nav_buttons_;
};

class SeriesDetailActivity : public ActivityBase {
public:
    SeriesDetailActivity(const std::string& series_id, const std::string& title_hint)
        : series_id_(series_id), title_hint_(title_hint), rec_token_(std::make_shared<RequestToken>()) {}
    ~SeriesDetailActivity() override { rec_token_->cancel(); }

    brls::View* createContentView() override {
        telemetryEvent(TelemetryLevel::Info, "detail", "create", {{"series_id", series_id_}});
        auto* root = new brls::Box(brls::Axis::COLUMN);
        layoutFlexFillRemaining(root);
        root->setPadding(10);
        stylePage(root);
        status_ = makeLabel("加载分集中…");
        styleLabel(status_, true);
        root->addView(status_);

        info_ = new brls::Box(brls::Axis::ROW);
        layoutIntrinsicHeight(info_);
        info_->setMinHeight(210.f);
        cover_ = new brls::Image();
        cover_->setWidth(145.f);
        cover_->setHeight(195.f);
        cover_->setScalingType(brls::ImageScalingType::FILL);
        info_->addView(cover_);
        auto* metadata = new brls::Box(brls::Axis::COLUMN);
        metadata->setGrow(1.f);
        title_ = makeLabel(title_hint_.empty() ? series_id_ : title_hint_);
        title_->setFontSize(28.f);
        styleLabel(title_);
        metadata->addView(title_);
        tags_ = makeLabel("题材信息以来源页面为准");
        tags_->setFontSize(18.f);
        styleLabel(tags_, true);
        metadata->addView(tags_);
        rating_ = makeLabel("暂无评分");
        styleLabel(rating_, true);
        metadata->addView(rating_);
        synopsis_ = makeLabel("简介加载中…");
        synopsis_->setSingleLine(false);
        synopsis_->setMaxHeight(94.f);
        styleLabel(synopsis_);
        metadata->addView(synopsis_);
        auto* actions = new brls::Box(brls::Axis::ROW);
        layoutIntrinsicHeight(actions);
        resume_ = makeButton("继续观看");
        from_first_ = makeButton("从第1集开始");
        styleButton(resume_, true);
        styleButton(from_first_);
        resume_->setState(brls::ButtonState::DISABLED);
        from_first_->setState(brls::ButtonState::DISABLED);
        actions->addView(resume_);
        actions->addView(from_first_);
        metadata->addView(actions);
        info_->addView(metadata);
        root->addView(info_);

        auto* body = new DetailBodyLayout();
        layoutFlexFillRemaining(body);
        auto* episodes = new brls::Box(brls::Axis::COLUMN);
        layoutFlexFillRemaining(episodes);
        pager_ = new brls::Box(brls::Axis::ROW);
        layoutIntrinsicHeight(pager_);
        episodes->addView(pager_);
        scroll_ = new brls::ScrollingFrame();
        layoutFlexScrollArea(scroll_);
        episode_grid_ = new brls::Box(brls::Axis::ROW);
        layoutWrapRowBox(episode_grid_);
        episode_grid_->setPadding(4);
        scroll_->setContentView(episode_grid_);
        episodes->addView(scroll_);
        body->addView(episodes);

        rec_scroll_ = new brls::ScrollingFrame();
        rec_scroll_->setWidth(176.f);
        rec_scroll_->setMinWidth(176.f);
        rec_scroll_->setMaxWidth(176.f);
        rec_scroll_->setGrow(0.f);
        rec_panel_ = new brls::Box(brls::Axis::COLUMN);
        layoutScrollContent(rec_panel_);
        rec_panel_->addView(makeLabel("相关推荐"));
        rec_panel_->addView(makeLabel("加载中…"));
        rec_scroll_->setContentView(rec_panel_);
        body->addView(rec_scroll_);
        body->bindParts(episodes, rec_scroll_);
        root->addView(body);
        loadEpisodes();
        telemetryEvent(TelemetryLevel::Info, "detail", "built", {{"series_id", series_id_}});
        return wrapWithBack(root, title_hint_.empty() ? series_id_ : title_hint_);
    }

private:
    void populateEpisodeGrid() {
        brls::Application::giveFocus(from_first_);
        while (!episode_grid_->getChildren().empty())
            episode_grid_->removeView(episode_grid_->getChildren().front());
        while (!pager_->getChildren().empty()) pager_->removeView(pager_->getChildren().front());
        const int page_size = 20;
        const int pages = std::max(1, (static_cast<int>(detail_.episodes.size()) + page_size - 1) / page_size);
        episode_page_ = std::max(0, std::min(episode_page_, pages - 1));
        auto* previous = makeButton("上一页");
        auto* page_label = makeLabel("分集 · 第" + std::to_string(episode_page_ + 1) + "/" +
                                     std::to_string(pages) + "页");
        auto* next = makeButton("下一页");
        styleButton(previous);
        styleButton(next);
        previous->setState(episode_page_ > 0 ? brls::ButtonState::ENABLED : brls::ButtonState::DISABLED);
        next->setState(episode_page_ + 1 < pages ? brls::ButtonState::ENABLED : brls::ButtonState::DISABLED);
        bindButtonAction(previous, [this]() {
            if (episode_page_ > 0) {
                episode_page_--;
                populateEpisodeGrid();
            }
        });
        bindButtonAction(next, [this, pages]() {
            if (episode_page_ + 1 < pages) {
                episode_page_++;
                populateEpisodeGrid();
            }
        });
        pager_->addView(previous);
        page_label->setGrow(1.f);
        pager_->addView(page_label);
        pager_->addView(next);
#ifdef DEBUG
        nativeLog("series: episode_grid begin count=" + std::to_string(detail_.episodes.size()));
#endif
        int unavailable = 0;
        const int start = episode_page_ * page_size;
        const int end = std::min(static_cast<int>(detail_.episodes.size()), start + page_size);
        for (int episode_i = start; episode_i < end; ++episode_i) {
            const auto& ep = detail_.episodes[static_cast<size_t>(episode_i)];
            const std::string label =
                std::to_string(ep.vid_index) + (ep.web_available ? "" : " · 不可用");
            auto* cell = makeButton(label);
            styleButton(cell);
            cell->setWidth(kEpisodeCellW);
            cell->setMinWidth(kEpisodeCellW);
            layoutIntrinsicHeight(cell);
            cell->setShrink(0.f);
            if (!ep.web_available) {
                unavailable++;
                cell->setState(brls::ButtonState::DISABLED);
                const int idx = ep.vid_index;
                cell->registerAction(
                    "", brls::BUTTON_A,
                    [idx](brls::View*) {
#ifdef DEBUG
                        nativeLog("series: episode_unavailable idx=" + std::to_string(idx));
#endif
                        return true;
                    },
                    true, false);
            } else {
                const std::string vid = ep.vid;
                const int idx = ep.vid_index;
                bindButtonAction(cell, [this, vid, idx]() {
#ifdef DEBUG
                    nativeLog("series: episode_activate idx=" + std::to_string(idx) + " vid=" + vid);
#endif
                    openPlayer(series_id_, detail_.series_title, vid, idx, detail_.total, &detail_);
                });
            }
            episode_grid_->addView(cell);
        }
#ifdef DEBUG
        nativeLog("series: episode_grid end unavailable=" + std::to_string(unavailable));
#endif
    }

    void bindPlaybackActions() {
        if (detail_.episodes.empty()) return;
        const EpisodeItem* first = nullptr;
        for (const auto& ep : detail_.episodes)
            if (ep.web_available) {
                first = &ep;
                break;
            }
        if (first) {
            from_first_->setState(brls::ButtonState::ENABLED);
            bindButtonAction(from_first_, [this, ep = *first]() {
                openPlayer(series_id_, detail_.series_title, ep.vid, ep.vid_index, detail_.total, &detail_);
            });
        }
        history().reload();
        const auto entries = history().list();
        auto resume = std::find_if(entries.begin(), entries.end(),
                                   [this](const HistoryEntry& entry) { return entry.series_id == series_id_; });
        if (resume != entries.end() && !resume->vid.empty()) {
            resume_->setText("继续第" + std::to_string(resume->episode_index) + "集");
            resume_->setState(brls::ButtonState::ENABLED);
            const HistoryEntry entry = *resume;
            bindButtonAction(resume_, [this, entry]() {
                openPlayer(entry.series_id, detail_.series_title, entry.vid, entry.episode_index, detail_.total,
                           &detail_);
            });
        } else if (first) {
            resume_->setText("开始观看");
            resume_->setState(brls::ButtonState::ENABLED);
            bindButtonAction(resume_, [this, ep = *first]() {
                openPlayer(series_id_, detail_.series_title, ep.vid, ep.vid_index, detail_.total, &detail_);
            });
        }
    }

    void loadRecommendations() {
        rec_token_->cancel();
        rec_token_ = std::make_shared<RequestToken>();
        const auto token = rec_token_;
        runAsyncResult<CatalogPage>(
            token,
            []() {
                const std::string url = std::string(SITE_ORIGIN) + "/category/real-drama";
                auto response = fetchText(url);
                if (!response.error.empty()) throw std::runtime_error(response.error);
                return parseCatalogHtml(response.body, "real-drama", 1, url);
            },
            [this, token](CatalogPage page) {
                if (!token->alive()) return;
                while (!rec_panel_->getChildren().empty()) rec_panel_->removeView(rec_panel_->getChildren().front());
                rec_panel_->addView(makeLabel("相关推荐"));
                int count = 0;
                for (const auto& item : page.results) {
                    if (item.series_id == series_id_) continue;
                    rec_panel_->addView(new PosterCard(item));
                    if (++count >= 2) break;
                }
                if (count == 0) rec_panel_->addView(makeLabel("暂无推荐"));
            },
            [this, token](const std::string&) {
                if (!token->alive()) return;
                while (!rec_panel_->getChildren().empty()) rec_panel_->removeView(rec_panel_->getChildren().front());
                rec_panel_->addView(makeLabel("推荐暂不可用"));
            });
    }

    void loadEpisodes() {
        const std::string url = std::string(SITE_ORIGIN) + "/player/" + series_id_;
        struct LoadedDetail {
            SeriesDetail detail;
            std::string html;
        };
        runAsyncResult<LoadedDetail>(
            token_,
            [url, sid = series_id_]() {
                auto r = fetchText(url);
                if (!r.error.empty()) throw std::runtime_error(r.error);
                return LoadedDetail{parseEpisodeListFromHtml(r.body, sid), std::move(r.body)};
            },
            [this](LoadedDetail loaded) {
                detail_ = std::move(loaded.detail);
                if (!title_hint_.empty()) detail_.series_title = title_hint_;
                telemetryEvent(TelemetryLevel::Info, "series", "episodes_loaded",
                               {{"series_id", series_id_}, {"episodes", std::to_string(detail_.total)}});
                status_->setText(detail_.series_title + " · " + std::to_string(detail_.total) + " 集");
                title_->setText(detail_.series_title);
                synopsis_->setText(detail_.synopsis.empty() ? "来源页面暂无简介" : detail_.synopsis);
                std::string tag_text;
                for (const auto& tag : detail_.tags) tag_text += (tag_text.empty() ? "" : " · ") + tag;
                tags_->setText(tag_text.empty() ? "题材信息以来源页面为准" : tag_text);
                if (!detail_.cover.empty()) loadCoverAsync(cover_, detail_.cover, token_);
                if (!detail_.episodes.empty()) {
                    const auto social =
                        parsePublicDetailsFromHtml(loaded.html, series_id_, detail_.episodes.front().vid);
                    if (social.success && social.rating)
                        rating_->setText("评分 " + std::to_string(*social.rating));
                    else
                        rating_->setText("暂无评分");
                }
                bindPlaybackActions();
                populateEpisodeGrid();
                loadRecommendations();
            },
            [this](const std::string& e) {
                status_->setText("错误: " + e);
                telemetryEvent(TelemetryLevel::Error, "series", "episodes_failed",
                               {{"series_id", series_id_}});
            });
    }

    std::string series_id_, title_hint_;
    SeriesDetail detail_;
    int episode_page_{0};
    brls::Label* status_{nullptr};
    brls::Label* title_{nullptr};
    brls::Label* tags_{nullptr};
    brls::Label* rating_{nullptr};
    brls::Label* synopsis_{nullptr};
    brls::Image* cover_{nullptr};
    brls::Box* info_{nullptr};
    brls::Box* pager_{nullptr};
    brls::ScrollingFrame* scroll_{nullptr};
    brls::Box* episode_grid_{nullptr};
    brls::Box* rec_panel_{nullptr};
    brls::ScrollingFrame* rec_scroll_{nullptr};
    brls::Button* resume_{nullptr};
    brls::Button* from_first_{nullptr};
    std::shared_ptr<RequestToken> rec_token_;
};

void pushScreenOrientationPicker() {
    const ScreenOrientationMode current = hongguoOrientationStore().mode();
    std::vector<std::string> labels{"横屏", "竖屏·顺时针", "竖屏·逆时针"};
    int selected = 0;
    if (current == ScreenOrientationMode::PortraitClockwise)
        selected = 1;
    else if (current == ScreenOrientationMode::PortraitCounterClockwise)
        selected = 2;
    auto* dropdown = new brls::Dropdown(
        "屏幕方向", labels,
        [](int choice) {
            if (choice < 0) return;
            const ScreenOrientationMode mode =
                choice == 1 ? ScreenOrientationMode::PortraitClockwise
                            : choice == 2 ? ScreenOrientationMode::PortraitCounterClockwise
                                          : ScreenOrientationMode::Landscape;
            hongguoApplyScreenOrientation(mode, true);
        },
        selected);
    brls::Application::pushActivity(new brls::Activity(dropdown));
}

void openMainTabs() { brls::Application::pushActivity(new MainActivity()); }

void openSeriesDetail(const std::string& series_id, const std::string& title_hint) {
    telemetryEvent(TelemetryLevel::Info, "detail", "enter", {{"series_id", series_id}});
    brls::Application::pushActivity(new SeriesDetailActivity(series_id, title_hint));
}

}  // namespace hongguo::ui
