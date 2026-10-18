#include "launch_env.h"
#include <stdio.h>
#include <switch.h>

void hgFormatHosVersion(char* out, size_t outSize) {
    if (!out || outSize < 2) return;
    out[0] = '\0';
    u32 packed = hosversionGet();
    if (packed) {
        snprintf(out, outSize, "%u.%u.%u", (unsigned)HOSVER_MAJOR(packed), (unsigned)HOSVER_MINOR(packed),
                 (unsigned)HOSVER_MICRO(packed));
        return;
    }
    snprintf(out, outSize, "unknown");
}

const char* hgAppletTypeName(AppletType type) {
    switch (type) {
    case AppletType_None: return "None";
    case AppletType_Default: return "Default";
    case AppletType_Application: return "Application";
    case AppletType_SystemApplet: return "SystemApplet";
    case AppletType_LibraryApplet: return "LibraryApplet";
    case AppletType_OverlayApplet: return "OverlayApplet";
    case AppletType_SystemApplication: return "SystemApplication";
    default: return "Unknown";
    }
}

bool hgAppletAllowsWebLaunch(AppletType type) {
    return type == AppletType_Application || type == AppletType_SystemApplication;
}

bool hgAppletAllowsSoftwareKeyboard(AppletType type) {
    return hgAppletAllowsWebLaunch(type);
}

bool hgHosShowsBrowserCompatWarning(void) {
    u32 packed = hosversionGet();
    if (!packed) return false;
    return packed >= MAKEHOSVERSION(22, 0, 0);
}
