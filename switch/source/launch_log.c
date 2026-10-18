#include "launch_log.h"
#include "config.h"
#include <errno.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <sys/stat.h>

static FILE* g_log = NULL;
static bool g_log_failed = false;

static void hgLaunchLogMarkFailed(void) {
    g_log_failed = true;
    if (g_log) {
        fclose(g_log);
        g_log = NULL;
    }
}

static bool hgLaunchLogIoOk(int rc) {
    if (rc < 0) {
        hgLaunchLogMarkFailed();
        return false;
    }
    if (g_log && fflush(g_log) != 0) {
        hgLaunchLogMarkFailed();
        return false;
    }
    return true;
}

bool hgLaunchLogOpen(void) {
    if (g_log) return true;
    if (g_log_failed) return false;
    hgConfigEnsureDir();
    g_log = fopen(HG_LAUNCH_LOG_PATH, "a");
    if (!g_log) {
        g_log_failed = true;
        return false;
    }
    setvbuf(g_log, NULL, _IONBF, 0);
    if (!hgLaunchLogIoOk(fprintf(g_log, "\n===== launch session =====\n"))) return false;
    return true;
}

void hgLaunchLogClose(void) {
    if (g_log) {
        fclose(g_log);
        g_log = NULL;
    }
}

bool hgLaunchLogOk(void) {
    return g_log != NULL && !g_log_failed;
}

void hgLaunchLogLine(const char* fmt, ...) {
    if (!fmt || !g_log || g_log_failed) return;
    va_list ap;
    va_start(ap, fmt);
    int n = vfprintf(g_log, fmt, ap);
    va_end(ap);
    if (!hgLaunchLogIoOk(n)) return;
    if (!hgLaunchLogIoOk(fputc('\n', g_log))) return;
}

void hgLaunchLogStatPath(const char* label, const char* path) {
    if (!label || !path || !g_log || g_log_failed) return;
    struct stat st;
    errno = 0;
    int r = stat(path, &st);
    if (r == 0) {
        if (!hgLaunchLogIoOk(fprintf(g_log, "stat %s %s: exists mode=0%o size=%lld\n", label, path,
                                     (unsigned)(st.st_mode & 0777), (long long)st.st_size)))
            return;
    } else {
        if (!hgLaunchLogIoOk(
                fprintf(g_log, "stat %s %s: missing (errno=%d)\n", label, path, errno != 0 ? errno : EIO)))
            return;
    }
}
