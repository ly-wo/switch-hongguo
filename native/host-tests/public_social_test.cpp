#include "hongguo/public_social.hpp"
#include "hongguo/test_assert.hpp"
#include "hongguo/utf8_util.hpp"

#include <fstream>
#include <iostream>
#include <string>

static std::string readFixture(const char* name) {
    std::ifstream in(std::string(HONGGUO_FIXTURE_DIR) + "/" + name, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), {});
}

static std::string pageWithLoader(const std::string& loader) {
    return "<script>window._ROUTER_DATA = {\"loaderData\":{\"player\":" + loader + "}};</script>";
}

int main() {
    HONGGUO_TEST_ASSERT(hongguo::formatPlaybackTime(125) == "02:05");
    HONGGUO_TEST_ASSERT(hongguo::formatPlaybackTime(-1) == "00:00");

    const std::string cn = "红果短剧测试中文一二三四五六七八九十";
    const auto cut = hongguo::utf8TruncateChars(cn, 5);
    HONGGUO_TEST_ASSERT(cut.size() < cn.size());
    HONGGUO_TEST_ASSERT(cut.find("红") != std::string::npos);

    const auto html = readFixture("player-ui-public-reference.html");
    if (!html.empty()) {
        const auto ok = hongguo::parsePublicDetailsFromHtml(html, "7696437705822981182", "7696465714986634265");
        HONGGUO_TEST_ASSERT(ok.success);
        HONGGUO_TEST_ASSERT(!ok.rating.has_value());
        HONGGUO_TEST_ASSERT(ok.episode_reviews.size() == 15);
    }

    const auto bad = hongguo::parsePublicDetailsFromHtml(html.empty() ? "<html/>" : html, "000", "1");
    HONGGUO_TEST_ASSERT(!bad.success);

    const auto missing_vid = hongguo::parsePublicDetailsFromHtml(
        pageWithLoader("{\"isSuccess\":true,\"seriesDetail\":{\"series_id\":\"123456\"}}"), "123456", "654321");
    HONGGUO_TEST_ASSERT(!missing_vid.success);

    const auto bounds = hongguo::parsePublicDetailsFromHtml(
        pageWithLoader(
            "{\"isSuccess\":true,\"seriesDetail\":{\"series_id\":\"123456\"},\"vid\":\"654321\","
            "\"seriesSocialInfo\":{\"rating\":999,\"rating_count\":18446744073709551615,"
            "\"series_like_count\":1e300},\"episodeSocialInfo\":{\"reviews\":{\"total_count\":"
            "18446744073709551615,\"reviews\":[{\"content\":\"有效中文评论\",\"digg_count\":"
            "18446744073709551615,\"rating\":999}]}}}"),
        "123456", "654321");
    HONGGUO_TEST_ASSERT(bounds.success);
    HONGGUO_TEST_ASSERT(!bounds.rating.has_value());
    HONGGUO_TEST_ASSERT(!bounds.rating_count.has_value());
    HONGGUO_TEST_ASSERT(!bounds.like_count.has_value());
    HONGGUO_TEST_ASSERT(!bounds.episode_review_total.has_value());
    HONGGUO_TEST_ASSERT(bounds.episode_reviews.size() == 1);
    HONGGUO_TEST_ASSERT(!bounds.episode_reviews[0].likes.has_value());
    HONGGUO_TEST_ASSERT(!bounds.episode_reviews[0].rating.has_value());

    const auto float_boundary = hongguo::parsePublicDetailsFromHtml(
        pageWithLoader(
            "{\"isSuccess\":true,\"seriesDetail\":{\"series_id\":\"123456\"},\"vid\":\"654321\","
            "\"seriesSocialInfo\":{\"series_like_count\":9223372036854775808.0,"
            "\"rating_count\":9223372036854774784.0}}"),
        "123456", "654321");
    HONGGUO_TEST_ASSERT(float_boundary.success);
    HONGGUO_TEST_ASSERT(!float_boundary.like_count.has_value());
    HONGGUO_TEST_ASSERT(float_boundary.rating_count.has_value());
    HONGGUO_TEST_ASSERT(*float_boundary.rating_count == 9223372036854774784LL);

    std::cout << "public_social_test: ok\n";
    return 0;
}
