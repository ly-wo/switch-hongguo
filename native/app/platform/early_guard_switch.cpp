#include "early_guard.hpp"

#include "hongguo/native_log.hpp"
#include "hongguo/version.hpp"

#include <switch.h>

#include <cstdio>
#include <string>

namespace hongguo::platform {

static std::string formatResultHex(Result rc) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%08X", static_cast<unsigned>(rc));
    return std::string(buf);
}

bool ensureApplicationModeOrShowConsoleHelp() {
    u64 is_app_flag = 0;
    const Result is_app_res = svcGetInfo(&is_app_flag, InfoType_IsApplication, CUR_PROCESS_HANDLE, 0);
    if (R_SUCCEEDED(is_app_res) && is_app_flag != 0) return true;

    const AppletType applet_type = appletGetAppletType();
    const std::string rc_hex = formatResultHex(is_app_res);
    if (R_SUCCEEDED(is_app_res)) {
        hongguo::nativeLog("startup guard: blocked AppletType=" + std::to_string(static_cast<int>(applet_type)) +
                           " IsApplication flag=" + std::to_string(is_app_flag));
    } else {
        hongguo::nativeLog("startup guard: blocked AppletType=" + std::to_string(static_cast<int>(applet_type)) +
                           " IsApplication query failed rc=0x" + rc_hex);
    }

    consoleInit(nullptr);
    printf("\n");
    printf("hongguo-native v%s\n", HONGGUO_NATIVE_VERSION);
    printf("================================================================================\n");
    printf("Application mode required\n");
    printf("\n");
    if (R_SUCCEEDED(is_app_res)) {
        printf("Album/Applet detected (not Application mode).\n");
    } else {
        printf("Mode could not be verified (IsApplication query failed).\n");
    }
    printf("This NRO has not entered the player yet; low memory may cause 2003-0008.\n");
    printf("\n");
    printf("Fix (no PC needed):\n");
    printf("  1. Press HOME\n");
    printf("  2. Hold R, pick any installed game (keep R through selection until hbmenu)\n");
    printf("  3. Launch hongguo-native from hbmenu\n");
    printf("\n");
    printf("Note: Album hbmenu is still Applet mode; Title Override (hold R) is required.\n");
    printf("\n");
    printf("Diagnostics: AppletType=%d  svcGetInfo(IsApplication) rc=0x%s flag=%llu\n",
           static_cast<int>(applet_type), rc_hex.c_str(), static_cast<unsigned long long>(is_app_flag));
    printf("NRO: sdmc:/switch/hongguo-native/hongguo-native.nro\n");
    printf("\n");
    printf("Press B or + to exit.\n");
    consoleUpdate(nullptr);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    while (appletMainLoop()) {
        consoleUpdate(nullptr);
        padUpdate(&pad);
        const u64 down = padGetButtonsDown(&pad);
        if (down & (HidNpadButton_B | HidNpadButton_Plus)) break;
    }
    consoleExit(nullptr);
    return false;
}

}  // namespace hongguo::platform
