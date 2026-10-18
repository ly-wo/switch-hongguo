#pragma once

#include "hongguo/types.hpp"

#include <string>
#include <utility>
#include <vector>

namespace hongguo {

/** Common genre chips + full modal list (matches upstream selector set). */
inline const std::vector<GenreOption>& catalogGenreOptions() {
    static const std::vector<GenreOption> k = {
        {"", "全部题材"},
        {"romance", "爱情"},
        {"period", "年代"},
        {"comeback", "逆袭"},
        {"legend", "传奇"},
        {"growth", "成长"},
        {"family", "家庭"},
        {"clan", "家族"},
        {"cute-kids", "萌宝"},
        {"suspense", "悬疑"},
        {"thriller", "惊悚"},
        {"horror", "恐怖"},
        {"supernatural", "志怪"},
        {"costume", "古装"},
        {"fantasy", "玄幻"},
        {"wonder", "奇幻"},
        {"urban", "都市"},
        {"youth", "青春"},
        {"comedy", "喜剧"},
        {"sci-fi", "科幻"},
        {"disaster", "灾难"},
        {"action-adventure", "动作冒险"},
        {"war", "战争"},
        {"variety", "综艺"},
        {"drama", "剧情"},
    };
    return k;
}

enum class CatalogCompletionFilter { All, Completed, Ongoing, Unknown };

inline const std::vector<const char*>& catalogCompletionOptions() {
    static const std::vector<const char*> k = {"全部", "已完结", "连载中"};
    return k;
}

inline const char* catalogCompletionLabel(CatalogCompletionFilter f) {
    switch (f) {
        case CatalogCompletionFilter::All:
            return "全部";
        case CatalogCompletionFilter::Completed:
            return "已完结";
        case CatalogCompletionFilter::Ongoing:
            return "连载中";
        case CatalogCompletionFilter::Unknown:
            return "未知";
    }
    return "全部";
}

/**
 * Owns one already-fetched catalog page. Changing the completion filter never
 * changes the page number, pagination metadata, or triggers another request.
 */
class CatalogCurrentPageState {
public:
    void setLoadedPage(CatalogPage page) { page_ = std::move(page); }
    void setCompletionFilter(CatalogCompletionFilter filter) { filter_ = filter; }

    CatalogCompletionFilter completionFilter() const { return filter_; }
    int page() const { return page_.page; }
    int totalPages() const { return page_.total_pages; }
    const CatalogPage& loadedPage() const { return page_; }

    std::vector<CatalogItem> visibleItems() const {
        std::vector<CatalogItem> visible;
        visible.reserve(page_.results.size());
        for (const auto& item : page_.results) {
            if (filter_ == CatalogCompletionFilter::Completed &&
                item.completion != CatalogCompletion::Completed)
                continue;
            if (filter_ == CatalogCompletionFilter::Ongoing &&
                item.completion != CatalogCompletion::Ongoing)
                continue;
            if (filter_ == CatalogCompletionFilter::Unknown &&
                item.completion != CatalogCompletion::Unknown)
                continue;
            visible.push_back(item);
        }
        return visible;
    }

private:
    CatalogPage page_;
    CatalogCompletionFilter filter_{CatalogCompletionFilter::All};
};

}  // namespace hongguo
