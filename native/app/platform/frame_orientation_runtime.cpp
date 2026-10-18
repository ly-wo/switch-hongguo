#include "hongguo/frame_orientation_hook.h"
#include "hongguo/orientation_mapping.hpp"
#include "hongguo/screen_orientation.hpp"
#include "hongguo/screen_orientation_store.hpp"

#include <borealis.hpp>
#include <nanovg.h>

namespace {

hongguo::ScreenOrientationStore g_orientation;

}  // namespace

hongguo::ScreenOrientationStore& hongguoOrientationStore() { return g_orientation; }

void hongguoApplyScreenOrientation(hongguo::ScreenOrientationMode mode, bool persist) {
    g_orientation.setMode(mode);
    if (persist) g_orientation.saveToFile();
    hongguo_frame_orientation_apply_content_size();
}

void hongguo_frame_orientation_apply_content_size(void) {
    const auto metrics = hongguo::metricsFor(g_orientation.mode());
    brls::Application::contentWidth = metrics.logical_width;
    brls::Application::contentHeight = metrics.logical_height;
    brls::Application::windowWidth = static_cast<int>(metrics.physical_width);
    brls::Application::windowHeight = static_cast<int>(metrics.physical_height);
    brls::Application::windowScale = 1.f;
    for (brls::Activity* activity : brls::Application::getActivitiesStack())
        activity->onWindowSizeChanged();
    brls::Application::setActiveEvent(true);
}

void hongguo_frame_orientation_override_content_size(int /*physical_width*/, int /*physical_height*/) {
    const auto metrics = hongguo::metricsFor(g_orientation.mode());
    brls::Application::contentWidth = metrics.logical_width;
    brls::Application::contentHeight = metrics.logical_height;
    brls::Application::windowScale = 1.f;
}

void hongguo_frame_orientation_begin(NVGcontext* vg) {
    if (!vg || g_orientation.mode() == hongguo::ScreenOrientationMode::Landscape) return;
    nvgSave(vg);
    float xform[6];
    hongguo::orientationNanoVgTransform(g_orientation.mode(), xform);
    nvgTransform(vg, xform[0], xform[1], xform[2], xform[3], xform[4], xform[5]);
    const auto metrics = hongguo::metricsFor(g_orientation.mode());
    nvgScissor(vg, 0.f, 0.f, metrics.logical_width, metrics.logical_height);
}

void hongguo_frame_orientation_end(NVGcontext* vg) {
    if (!vg || g_orientation.mode() == hongguo::ScreenOrientationMode::Landscape) return;
    nvgRestore(vg);
}

void hongguo_frame_orientation_map_touch(float* x, float* y) {
    if (!x || !y) return;
    const auto mapped = hongguo::mapPhysicalPointToLogical(g_orientation.mode(), *x, *y);
    *x = mapped.first;
    *y = mapped.second;
}

void hongguo_frame_orientation_remap_navigation(bool* up, bool* right, bool* down, bool* left) {
    if (!up || !right || !down || !left) return;
    hongguo::remapNavigation(g_orientation.mode(), *up, *right, *down, *left);
}

void hongguo_frame_orientation_remap_analog(float* axis_x, float* axis_y) {
    if (!axis_x || !axis_y) return;
    hongguo::remapAnalog(g_orientation.mode(), *axis_x, *axis_y);
}

int hongguo_frame_orientation_is_portrait_ui(void) {
    return g_orientation.mode() == hongguo::ScreenOrientationMode::Landscape ? 0 : 1;
}

int hongguo_frame_orientation_current_mode(void) {
    return static_cast<int>(g_orientation.mode());
}

hongguo::ScreenOrientationMode hongguo_frame_orientation_current_mode_enum(void) { return g_orientation.mode(); }
