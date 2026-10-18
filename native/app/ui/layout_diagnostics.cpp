#include "layout_diagnostics.hpp"

#include "hongguo/native_log.hpp"

#include <borealis/core/application.hpp>

#include <cstdio>
#include <string>

#ifdef BOREALIS_USE_OPENGL
#include <glad/glad.h>
#endif

namespace hongguo::ui {

static void logRect(const char* tag, brls::View* v) {
    if (!v) {
        nativeLog(std::string("layout: ") + tag + " (null)");
        return;
    }
    const brls::Rect r = v->getFrame();
    nativeLog(std::string("layout: ") + tag + " x=" + std::to_string(r.getMinX()) + " y=" + std::to_string(r.getMinY()) +
              " w=" + std::to_string(r.getWidth()) + " h=" + std::to_string(r.getHeight()));
}

void logViewRect(const char* tag, brls::View* v) { logRect(tag, v); }

void logCatalogLayoutTree(brls::View* tab, brls::View* content, brls::View* scroll, brls::View* grid,
                          brls::View* first_poster) {
#ifdef DEBUG
    logRect("home_content", tab);
    logRect("catalog_panel", content);
    logRect("catalog_scroll", scroll);
    logRect("catalog_grid", grid);
    logRect("first_poster", first_poster);
#endif
}

void logFirstFramesRenderDiagnostics(int frame_index) {
#ifdef DEBUG
#if defined(BOREALIS_USE_OPENGL) && defined(__SWITCH__)
    const GLenum err = glGetError();
    GLint vp[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_VIEWPORT, vp);
    const char* gl_ver = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    char err_hex[12];
    std::snprintf(err_hex, sizeof(err_hex), "%04X", static_cast<unsigned>(err));
    nativeLog(std::string("render: frame=") + std::to_string(frame_index) +
              " nvg_backend=GL3 (USE_GLES2 off) gl_err=0x" + err_hex + " viewport=" +
              std::to_string(vp[0]) + "," + std::to_string(vp[1]) + "," + std::to_string(vp[2]) + "," +
              std::to_string(vp[3]) + " gl=\"" + (gl_ver ? gl_ver : "?") + "\" content=" +
              std::to_string(brls::Application::contentWidth) + "x" +
              std::to_string(brls::Application::contentHeight));
#else
    nativeLog("render: frame=" + std::to_string(frame_index) + " (no GL diag on this target)");
#endif
#endif
}

void noteCoverLoadResult(bool ok) {
#ifdef DEBUG
    static int ok_count = 0;
    static int fail_count = 0;
    static bool logged_summary = false;
    if (ok)
        ok_count++;
    else
        fail_count++;
    if (!logged_summary && (ok_count + fail_count) >= 24) {
        nativeLog("covers: loaded_ok=" + std::to_string(ok_count) + " failed=" + std::to_string(fail_count));
        logged_summary = true;
    } else if (!logged_summary && fail_count > 0 && (ok_count + fail_count) == 1) {
        nativeLog(std::string("covers: first_image=") + (ok ? "ok" : "fail"));
    }
#endif
}

}  // namespace hongguo::ui
