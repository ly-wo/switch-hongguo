#include <borealis.hpp>
#include <borealis/core/activity.hpp>

#include "hongguo_activities.hpp"
#include "hongguo/http_client.hpp"
#include "hongguo/native_log.hpp"
#include "hongguo/telemetry.hpp"
#include "hongguo/screen_orientation_store.hpp"
#include "hongguo/version.hpp"
#include "hongguo/frame_orientation_hook.h"
#include "platform/early_guard.hpp"

#include "ui/brls_helpers.hpp"
#include "ui/layout_diagnostics.hpp"

#include <string>

namespace {
void configureApprovedTheme() {
    auto& light = brls::Theme::getLightTheme();
    light.addColor("brls/clear", nvgRGB(250, 250, 248));
    light.addColor("brls/background", nvgRGB(250, 250, 248));
    light.addColor("brls/text", nvgRGB(43, 45, 52));
    light.addColor("brls/accent", nvgRGB(244, 112, 96));
    light.addColor("brls/click_pulse", nvgRGBA(244, 112, 96, 42));
    light.addColor("brls/highlight/background", nvgRGB(255, 243, 239));
    light.addColor("brls/highlight/color1", nvgRGB(244, 112, 96));
    light.addColor("brls/highlight/color2", nvgRGB(255, 174, 158));
    light.addColor("brls/sidebar/background", nvgRGB(255, 244, 241));
    light.addColor("brls/sidebar/active_item", nvgRGB(244, 112, 96));
    light.addColor("brls/button/primary_enabled_background", nvgRGB(244, 112, 96));
    light.addColor("brls/button/highlight_enabled_text", nvgRGB(244, 112, 96));
    light.addColor("brls/list/listItem_value_color", nvgRGB(244, 112, 96));
    light.addColor("brls/slider/line_filled", nvgRGB(244, 112, 96));
}
}  // namespace

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;
    hongguo::nativeLogInit();
#ifdef DEBUG
    hongguo::telemetryInit(HONGGUO_NATIVE_VERSION, "debug");
#else
    hongguo::telemetryInit(HONGGUO_NATIVE_VERSION, "release");
#endif
    if (!hongguo::platform::ensureApplicationModeOrShowConsoleHelp()) {
        hongguo::telemetryEvent(hongguo::TelemetryLevel::Warning, "app", "blocked_non_application_mode");
        hongguo::telemetryShutdown();
        return 0;
    }
    hongguo::httpConfigureCaBundle();
    hongguo::telemetryEvent(hongguo::TelemetryLevel::Info, "app", "startup", {{"mode", "application"}});
#ifdef DEBUG
    hongguo::nativeLog(std::string("startup: v") + HONGGUO_NATIVE_VERSION + " application mode");
#else
    hongguo::nativeLog("startup: application mode");
#endif

#ifdef DEBUG
    hongguo::nativeLog("gui: before Application::init");
#endif
    if (!brls::Application::init()) {
        hongguo::nativeLog("fatal: Application::init failed");
        hongguo::telemetryEvent(hongguo::TelemetryLevel::Error, "app", "gui_init_failed");
        hongguo::telemetryShutdown();
        return 1;
    }
#ifdef DEBUG
    hongguo::nativeLog("gui: after Application::init");
#endif
    // Approved native UI uses one explicit near-white/coral palette regardless of the console setting.
    brls::Application::getPlatform()->setThemeVariant(brls::ThemeVariant::LIGHT);
    configureApprovedTheme();
    brls::Application::getPlatform()->exitToHomeMode(true);
    brls::Application::createWindow(std::string("hongguo-native v") + HONGGUO_NATIVE_VERSION);
    hongguoOrientationStore().loadFromFile();
    hongguo_frame_orientation_apply_content_size();
#ifdef DEBUG
    hongguo::nativeLog("gui: window created, opening root UI");
#endif
    hongguo::ui::openMainTabs();
    hongguo::telemetryEvent(hongguo::TelemetryLevel::Info, "app", "ui_ready");
#ifdef DEBUG
    hongguo::nativeLog("gui: root UI pushed");
#endif

    while (brls::Application::mainLoop()) {
#ifdef DEBUG
        static int render_diag_frames = 0;
        if (render_diag_frames < 3) {
            hongguo::ui::logFirstFramesRenderDiagnostics(render_diag_frames);
            render_diag_frames++;
        }
#endif
        hongguo::telemetryHeartbeat();
    }
    hongguo::shutdownHttpWorkers();
    hongguo::nativeLog("shutdown");
    hongguo::telemetryShutdown();
    return 0;
}
