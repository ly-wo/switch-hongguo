#include <stdio.h>
#include <string.h>
#include <switch.h>
#include "bridge_health.h"
#include "config.h"
#include "launch_env.h"
#include "launch_log.h"
#include "web_launcher.h"

#define HG_DIAG_VERSION "0.1.1-diag"

static void waitForA(PadState* pad) {
    while (appletMainLoop()) {
        padUpdate(pad);
        if (padGetButtonsDown(pad) & HidNpadButton_A) break;
    }
}

static void printResult(const HgWebLaunchResult* r, bool applet_closed) {
    if (!r) return;
    if (r->show_attempted) {
        printf("webConfigShow: 0x%x (%s)\n", r->show_result, R_SUCCEEDED(r->show_result) ? "OK" : "FAIL");
        printf("exit reason: 0x%x\n", r->exit_reason);
    } else {
        printf("webConfigShow: (not called)\n");
        if (r->show_result != 0xFFFFFFFF) {
            printf("last step rc: 0x%x\n", r->show_result);
        }
    }
    if (r->last_error[0]) printf("note: %s\n", r->last_error);
    if (applet_closed && r->show_attempted && r->show_ok) {
        printf("\nWebApplet closed.\n");
    }
}

static void logBootContext(const HgBridgeConfig* cfg) {
    char hos[32];
    hgFormatHosVersion(hos, sizeof(hos));
    AppletType at = appletGetAppletType();
    hgLaunchLogLine("hongguo-switch diagnostic %s", HG_DIAG_VERSION);
    hgLaunchLogLine("HOS=%s applet=%s (%d)", hos, hgAppletTypeName(at), (int)at);
    if (cfg) {
        hgLaunchLogLine("bridge target http://%s:%u/", cfg->host, (unsigned)cfg->port);
    }
}

int main(int argc, char* argv[]) {
    consoleInit(NULL);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    HgBridgeConfig cfg;
    hgConfigLoad(&cfg);

    bool log_ok = hgLaunchLogOpen();
    logBootContext(&cfg);
    if (!log_ok) {
        consoleClear();
        printf("hongguo-switch diagnostic %s\n\n", HG_DIAG_VERSION);
        printf("Warning: cannot write %s\n", HG_LAUNCH_LOG_PATH);
        printf("Press A.\n");
        consoleUpdate(NULL);
        waitForA(&pad);
    }

    while (appletMainLoop()) {
        consoleClear();
        char hos[32];
        hgFormatHosVersion(hos, sizeof(hos));
        AppletType at = appletGetAppletType();

        printf("hongguo-switch diagnostic %s\n", HG_DIAG_VERSION);
        printf("Not a verified crash fix — logs + checks only.\n\n");
        printf("HOS: %s\n", hos);
        printf("Applet: %s (%d)\n\n", hgAppletTypeName(at), (int)at);
        if (hgHosShowsBrowserCompatWarning()) {
            printf("Warning: browser compatibility unverified on HOS 22+.\n");
            printf("(Atmosphere/browser patches may still be required.)\n\n");
        }
        printf("Requires PC bridge: node bridge/server.js\n\n");
        printf("Bridge: http://%s:%u/\n", cfg.host, (unsigned)cfg.port);
        printf("Log: %s\n\n", HG_LAUNCH_LOG_PATH);
        printf("A  Open browse UI (WebApplet)\n");
        printf("X  Edit bridge IP/port (English prompts)\n");
        printf("+  Exit to Homebrew Menu\n");
        consoleUpdate(NULL);

        padUpdate(&pad);
        u64 down = padGetButtonsDown(&pad);
        if (down & HidNpadButton_Plus) break;

        if (down & HidNpadButton_X) {
            if (!hgAppletAllowsSoftwareKeyboard(at)) {
                consoleClear();
                printf("Config edit blocked in %s.\n\n", hgAppletTypeName(at));
                printf("Hold R while launching a game;\n");
                printf("enter hbmenu then run NRO.\n\nPress A.\n");
                consoleUpdate(NULL);
                hgLaunchLogLine("config edit blocked applet=%s", hgAppletTypeName(at));
                waitForA(&pad);
                continue;
            }
            char cfgErr[160];
            if (!hgConfigEditConsole(&cfg, cfgErr, sizeof(cfgErr)) && cfgErr[0]) {
                consoleClear();
                printf("Config: %s\nPress A.\n", cfgErr);
                consoleUpdate(NULL);
                waitForA(&pad);
            }
            logBootContext(&cfg);
        }

        if (down & HidNpadButton_A) {
            if (!hgAppletAllowsWebLaunch(at)) {
                consoleClear();
                printf("Launch blocked in %s.\n\n", hgAppletTypeName(at));
                printf("Hold R while launching a game;\n");
                printf("enter hbmenu then run NRO.\n\nPress A.\n");
                consoleUpdate(NULL);
                hgLaunchLogLine("launch blocked applet=%s (no network/web)", hgAppletTypeName(at));
                waitForA(&pad);
                continue;
            }

            hgLaunchLogLine("user pressed A launch");
            consoleClear();
            printf("Checking PC bridge (LAN)...\n");
            consoleUpdate(NULL);
            HgBridgeHealthResult health = hgBridgeHealthCheck(&cfg);
            hgLaunchLogLine("health init=0x%x connect=0x%x http=0x%x passed=%d %s", health.init_rc, health.connect_rc,
                            health.http_rc, health.passed ? 1 : 0, health.detail);
            if (!health.passed) {
                consoleClear();
                printf("PC bridge check failed.\n\n");
                printf("Start PC bridge, verify IP and Wi-Fi.\n\n");
                printf("Detail: %s\n", health.detail);
                if (R_FAILED(health.init_rc)) printf("socket init: 0x%x\n", health.init_rc);
                printf("\n(LAN reachability only — not video playback.)\n\nPress A.\n");
                consoleUpdate(NULL);
                waitForA(&pad);
                continue;
            }

            consoleClear();
            printf("Launching WebApplet...\n");
            consoleUpdate(NULL);
            HgWebLaunchResult res = hgLaunchBridgeWeb(&cfg);
            consoleClear();
            if (res.show_attempted) {
                printf("WebApplet closed.\n");
            }
            printResult(&res, res.show_attempted);
            if (!res.show_ok) {
                printf("\nPlayback was NOT started by the launcher.\n");
                if (!res.show_attempted) {
                    printf("WebApplet was not opened.\n");
                }
            }
            printf("\nPress A.\n");
            consoleUpdate(NULL);
            waitForA(&pad);
        }
    }

    hgLaunchLogLine("exit main");
    hgLaunchLogClose();
    consoleExit(NULL);
    return 0;
}
