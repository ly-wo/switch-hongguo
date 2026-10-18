#include "hongguo/catalog.hpp"
#include "hongguo/hongguo_web.hpp"
#include "hongguo/test_assert.hpp"

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

#ifndef HONGGUO_FIXTURE_DIR
#define HONGGUO_FIXTURE_DIR "fixtures"
#endif

static std::string fixturePath(const std::string& name) {
    return std::string(HONGGUO_FIXTURE_DIR) + "/" + name;
}

static std::string readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    HONGGUO_TEST_ASSERT(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

int main() {
    const std::string sid = "7694896136963755032";
    const std::string vid = "7694898085759028248";

    HONGGUO_TEST_ASSERT(hongguo::matchesPlayerRef("https://hongguoduanju.com/player/" + sid, sid, vid));
    HONGGUO_TEST_ASSERT(hongguo::matchesPlayerRef("https://hongguoduanju.com/player/" + sid + "/" + vid, sid, vid));
    HONGGUO_TEST_ASSERT(!hongguo::matchesPlayerRef("https://hongguoduanju.com/player/999/" + vid, sid, vid));
    HONGGUO_TEST_ASSERT(!hongguo::matchesPlayerRef("https://hongguoduanju.com.evil/player/" + sid, sid, vid));
    HONGGUO_TEST_ASSERT(
        hongguo::contentUrlMatchesVid("https://hongguoduanju.com/video/public/" + vid + "/360p.mp4", vid));
    HONGGUO_TEST_ASSERT(!hongguo::contentUrlMatchesVid(
        "https://hongguoduanju.com/video/public/999/360p.mp4?x=" + vid, vid));

    const std::string canonical = readFile(fixturePath("canonical-player-page.html"));
    auto play = hongguo::parsePlayFromPlayerHtml(canonical, vid, sid);
    HONGGUO_TEST_ASSERT(play.has_value());
    HONGGUO_TEST_ASSERT(play->url.find(vid) != std::string::npos);
    HONGGUO_TEST_ASSERT(play->source == "web");

    HONGGUO_TEST_ASSERT(!hongguo::parsePlayFromPlayerHtml("<html>no router</html>", vid, sid).has_value());
    HONGGUO_TEST_ASSERT(!hongguo::parsePlayFromPlayerHtml(canonical, "0000000000000000001", sid).has_value());
    HONGGUO_TEST_ASSERT(!hongguo::parsePlayFromPlayerHtml("<html><script id=\"__MODERN_ROUTER_DATA__\" "
                                                          "type=\"application/json\">{\"loaderData\":{}}</script></html>",
                                                          vid, sid)
                            .has_value());
    HONGGUO_TEST_ASSERT(!hongguo::parsePlayFromPlayerHtml(
                            "<html><script id=\"__MODERN_ROUTER_DATA__\" type=\"application/json\">{\"loaderData\":{"
                            "\"player_(series_id)/(vid)/page\":{\"series_id\":\"wrong\",\"vid\":\"x\"}}}</script>"
                            "<script type=\"application/ld+json\">{\"@type\":123,\"url\":\"/x\"}</script></html>",
                            vid, sid)
                            .has_value());

    const std::string playerHtml = readFile(fixturePath("player.html"));
    auto playReal = hongguo::parsePlayFromPlayerHtml(playerHtml, vid, sid);
    HONGGUO_TEST_ASSERT(playReal.has_value());
    HONGGUO_TEST_ASSERT(!playReal->url.empty());

    const std::string catalogHtml = readFile(fixturePath("catalog.html"));
    auto cat = hongguo::parseCatalogHtml(catalogHtml, "real-drama", 1, "https://hongguoduanju.com/category/real-drama");
    HONGGUO_TEST_ASSERT(cat.success);
    HONGGUO_TEST_ASSERT(!cat.results.empty());

    const std::string catalogReference = readFile(fixturePath("catalog-ui-reference.html"));
    const auto publicCatalog = hongguo::parseCatalogHtml(
        catalogReference, "real-drama", 1, "https://hongguoduanju.com/category/real-drama");
    HONGGUO_TEST_ASSERT(publicCatalog.success);
    HONGGUO_TEST_ASSERT(publicCatalog.genres.size() == 24);
    HONGGUO_TEST_ASSERT(!publicCatalog.results.empty());
    bool saw_completion_metadata = false;
    for (const auto& item : publicCatalog.results) {
        HONGGUO_TEST_ASSERT(!item.series_id.empty() && !item.series_title.empty());
        if (!item.episode_label.empty()) saw_completion_metadata = true;
    }
    HONGGUO_TEST_ASSERT(saw_completion_metadata);

    const std::string rankingReference = readFile(fixturePath("ranking-ui-reference.html"));
    const auto ranking = hongguo::parseRankHtml(
        rankingReference, "hot-drama", 1, "https://hongguoduanju.com/rank/hot-drama");
    HONGGUO_TEST_ASSERT(ranking.success);
    HONGGUO_TEST_ASSERT(ranking.results.size() == 20);
    HONGGUO_TEST_ASSERT(ranking.page >= 1 && ranking.total_pages >= ranking.page);
    for (const auto& item : ranking.results)
        HONGGUO_TEST_ASSERT(!item.series_id.empty() && !item.series_title.empty() && item.rank > 0);

    HONGGUO_TEST_ASSERT(hongguo::resolveSeriesIdInput("7694896136963755032") == "7694896136963755032");
    HONGGUO_TEST_ASSERT(hongguo::resolveSeriesIdInput("https://hongguoduanju.com/player/7694896136963755032") ==
                        "7694896136963755032");

    bool threw = false;
    try {
        hongguo::resolveSeriesIdInput("not-an-id");
    } catch (...) {
        threw = true;
    }
    HONGGUO_TEST_ASSERT(threw);

    auto detail = hongguo::parseEpisodeListFromHtml(playerHtml, sid);
    HONGGUO_TEST_ASSERT(!detail.episodes.empty());

    std::cout << "ok hongguo parser tests (" << cat.results.size() << " catalog items)\n";
    return 0;
}
