#pragma once
#include "config.h"
#include <switch.h>

typedef struct {
    bool launched;
    bool show_attempted;
    bool show_ok;
    Result show_result;
    WebExitReason exit_reason;
    char last_error[192];
} HgWebLaunchResult;

HgWebLaunchResult hgLaunchBridgeWeb(const HgBridgeConfig* cfg);
