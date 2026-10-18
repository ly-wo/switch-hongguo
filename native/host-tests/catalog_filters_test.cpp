#include "hongguo/catalog_filters.hpp"
#include "hongguo/test_assert.hpp"

#include <iostream>

int main() {
    const auto& g = hongguo::catalogGenreOptions();
    HONGGUO_TEST_ASSERT(g.size() == 25);
    HONGGUO_TEST_ASSERT(g.front().slug.empty());
    HONGGUO_TEST_ASSERT(g[1].slug == "romance" && g[1].label == "爱情");
    HONGGUO_TEST_ASSERT(g[2].slug == "period" && g[2].label == "年代");
    HONGGUO_TEST_ASSERT(g[24].slug == "drama" && g[24].label == "剧情");
    const auto& completion_options = hongguo::catalogCompletionOptions();
    HONGGUO_TEST_ASSERT(completion_options.size() == 3);
    HONGGUO_TEST_ASSERT(completion_options[0] == "全部");
    HONGGUO_TEST_ASSERT(completion_options[1] == "已完结");
    HONGGUO_TEST_ASSERT(completion_options[2] == "连载中");

    hongguo::CatalogPage loaded;
    loaded.page = 2;
    loaded.total_pages = 7;
    hongguo::CatalogItem completed;
    completed.series_id = "1";
    completed.series_title = "已完结";
    completed.completion = hongguo::CatalogCompletion::Completed;
    hongguo::CatalogItem in_progress;
    in_progress.series_id = "2";
    in_progress.series_title = "连载中";
    in_progress.completion = hongguo::CatalogCompletion::Ongoing;
    hongguo::CatalogItem no_status;
    no_status.series_id = "3";
    no_status.series_title = "未知";
    no_status.completion = hongguo::CatalogCompletion::Unknown;
    loaded.results = {completed, in_progress, no_status};
    hongguo::CatalogCurrentPageState state;
    state.setLoadedPage(loaded);
    state.setCompletionFilter(hongguo::CatalogCompletionFilter::Ongoing);
    const auto ongoing = state.visibleItems();
    HONGGUO_TEST_ASSERT(state.page() == 2);
    HONGGUO_TEST_ASSERT(state.totalPages() == 7);
    HONGGUO_TEST_ASSERT(ongoing.size() == 1);
    HONGGUO_TEST_ASSERT(ongoing[0].series_id == "2");
    state.setCompletionFilter(hongguo::CatalogCompletionFilter::All);
    const auto all = state.visibleItems();
    HONGGUO_TEST_ASSERT(state.page() == 2);
    HONGGUO_TEST_ASSERT(all.size() == 3);
    HONGGUO_TEST_ASSERT(all[2].series_id == "3");
    state.setCompletionFilter(hongguo::CatalogCompletionFilter::Completed);
    const auto done = state.visibleItems();
    HONGGUO_TEST_ASSERT(state.page() == 2);
    HONGGUO_TEST_ASSERT(done.size() == 1 && done[0].series_id == "1");
    std::cout << "catalog_filters_test: ok genres=" << g.size() << "\n";
    return 0;
}
