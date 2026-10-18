#include "hongguo/main_ui_layout.hpp"
#include "hongguo/test_assert.hpp"

#include <yoga/YGNode.h>
#include <yoga/Yoga.h>
#include <yoga/event/event.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {

constexpr float kLandW = 1280.f;
constexpr float kLandH = 720.f;
constexpr float kPortW = 720.f;
constexpr float kPortH = 1280.f;

struct LayoutDepth {
    int depth{0};
    int max_depth{0};
};

YGNodeRef makeDetailTree(YGNodeRef* body_out, YGNodeRef* rec_out, float root_w, float root_h) {
    YGNodeRef root = YGNodeNew();
    YGNodeStyleSetWidth(root, root_w);
    YGNodeStyleSetHeight(root, root_h);

    YGNodeRef body = YGNodeNew();
    YGNodeStyleSetFlexGrow(body, 1.f);
    YGNodeStyleSetFlexShrink(body, 1.f);
    YGNodeInsertChild(root, body, 0);

    YGNodeRef episodes = YGNodeNew();
    YGNodeStyleSetFlexGrow(episodes, 1.f);
    YGNodeStyleSetFlexShrink(episodes, 1.f);
    YGNodeInsertChild(body, episodes, 0);

    YGNodeRef rec = YGNodeNew();
    YGNodeStyleSetFlexGrow(rec, 0.f);
    YGNodeStyleSetFlexShrink(rec, 0.f);
    YGNodeInsertChild(body, rec, 1);

    hongguo::applyDetailBodyYoga(body, rec, root_h > root_w);
    if (body_out) *body_out = body;
    if (rec_out) *rec_out = rec;
    return root;
}

void simulateInvalidateStyleRecalc(YGNodeRef root, YGNodeRef body, float w, float h, bool portrait) {
    YGNodeStyleSetFlexDirection(body, portrait ? YGFlexDirectionColumn : YGFlexDirectionRow);
    YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
}

int runOldPathMaxDepth() {
    facebook::yoga::Event::reset();
    LayoutDepth stats;
    YGNodeRef body = nullptr;
    YGNodeRef rec = nullptr;
    YGNodeRef root = makeDetailTree(&body, &rec, kLandW, kLandH);
    const uintptr_t body_key = reinterpret_cast<uintptr_t>(body);
    YGNodeSetContext(body, reinterpret_cast<void*>(body_key));

    facebook::yoga::Event::subscribe(
        [&](const YGNode& node, facebook::yoga::Event::Type type, facebook::yoga::Event::Data) {
            if (type != facebook::yoga::Event::NodeLayout) return;
            if (reinterpret_cast<uintptr_t>(node.getContext()) != body_key) return;
            ++stats.depth;
            stats.max_depth = std::max(stats.max_depth, stats.depth);
            if (stats.depth > 48) return;
            simulateInvalidateStyleRecalc(root, body, kLandW, kLandH, false);
            --stats.depth;
        });

    stats.depth = 1;
    YGNodeCalculateLayout(root, kLandW, kLandH, YGDirectionLTR);
    stats.depth = 0;
    YGNodeFreeRecursive(root);
    facebook::yoga::Event::reset();
    return stats.max_depth;
}

struct SafePathResult {
    int max_depth{0};
    int helper_invocations{0};
};

SafePathResult runSafePathPortraitToggle() {
    facebook::yoga::Event::reset();
    SafePathResult out;
    bool portrait = false;
    float layout_w = kLandW;
    float layout_h = kLandH;
    int callback_depth = 0;
    YGNodeRef body = nullptr;
    YGNodeRef rec = nullptr;
    YGNodeRef root = makeDetailTree(&body, &rec, kLandW, kLandH);
    const uintptr_t body_key = reinterpret_cast<uintptr_t>(body);
    YGNodeSetContext(body, reinterpret_cast<void*>(body_key));

    facebook::yoga::Event::subscribe(
        [&](const YGNode& node, facebook::yoga::Event::Type type, facebook::yoga::Event::Data) {
            if (type != facebook::yoga::Event::NodeLayout) return;
            if (reinterpret_cast<uintptr_t>(node.getContext()) != body_key) return;
            ++callback_depth;
            out.max_depth = std::max(out.max_depth, callback_depth);
            const bool want_portrait = layout_h > layout_w;
            if (want_portrait != portrait) {
                portrait = want_portrait;
                ++out.helper_invocations;
                hongguo::applyDetailBodyYoga(body, rec, portrait);
            }
            --callback_depth;
        });

    auto calculate = [&](float w, float h) {
        layout_w = w;
        layout_h = h;
        YGNodeStyleSetWidth(root, w);
        YGNodeStyleSetHeight(root, h);
        YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
    };

    calculate(kLandW, kLandH);
    calculate(kPortW, kPortH);
    calculate(kLandW, kLandH);

    YGNodeFreeRecursive(root);
    facebook::yoga::Event::reset();
    return out;
}

float detailRecWidth(bool portrait) {
    const float w = portrait ? kPortW : kLandW;
    const float h = portrait ? kPortH : kLandH;
    YGNodeRef body = nullptr;
    YGNodeRef rec = nullptr;
    YGNodeRef root = makeDetailTree(&body, &rec, w, h);
    hongguo::applyDetailBodyYoga(body, rec, portrait);
    YGNodeCalculateLayout(root, w, h, YGDirectionLTR);
    const float rec_w = YGNodeLayoutGetWidth(rec);
    YGNodeFreeRecursive(root);
    return rec_w;
}

}  // namespace

int main() {
    const int old_depth = runOldPathMaxDepth();
    HONGGUO_TEST_ASSERT(old_depth > 8);

    const SafePathResult safe = runSafePathPortraitToggle();
    HONGGUO_TEST_ASSERT(safe.max_depth <= 2);
    HONGGUO_TEST_ASSERT(safe.helper_invocations >= 2);
    const float land_rec = detailRecWidth(false);
    HONGGUO_TEST_ASSERT(land_rec > hongguo::kDetailRecommendationsWidth - 2.f &&
                        land_rec < hongguo::kDetailRecommendationsWidth + 2.f);

    const float port_rec_h = [] {
        YGNodeRef body = nullptr;
        YGNodeRef rec = nullptr;
        YGNodeRef root = makeDetailTree(&body, &rec, kPortW, kPortH);
        hongguo::applyDetailBodyYoga(body, rec, true);
        YGNodeCalculateLayout(root, kPortW, kPortH, YGDirectionLTR);
        const float h = YGNodeLayoutGetHeight(rec);
        YGNodeFreeRecursive(root);
        return h;
    }();
    HONGGUO_TEST_ASSERT(port_rec_h > hongguo::kDetailRecommendationsPortraitHeight - 2.f &&
                        port_rec_h < hongguo::kDetailRecommendationsPortraitHeight + 2.f);

    std::printf("ok layout reentry old_depth=%d safe_depth=%d helper=%d land_rec=%.1f port_rec_h=%.1f\n",
                old_depth, safe.max_depth, safe.helper_invocations, land_rec, port_rec_h);
    return 0;
}
