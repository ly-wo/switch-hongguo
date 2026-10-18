#pragma once
#include "config.h"
#include <stdbool.h>
#include <stddef.h>
#include <switch/types.h>

#define HG_HEALTH_TOTAL_MS 4500

typedef struct {
    Result init_rc;
    Result connect_rc;
    Result http_rc;
    bool passed;
    char detail[160];
} HgBridgeHealthResult;

bool hgBridgeHealthHttpValid(const char* response, size_t len, char* err, size_t errlen);

#ifdef __SWITCH__
HgBridgeHealthResult hgBridgeHealthCheck(const HgBridgeConfig* cfg);
#endif
