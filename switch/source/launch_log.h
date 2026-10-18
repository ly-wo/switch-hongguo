#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <switch/types.h>

#define HG_LAUNCH_LOG_PATH "sdmc:/switch/hongguo-switch/launch.log"

bool hgLaunchLogOpen(void);
void hgLaunchLogClose(void);
bool hgLaunchLogOk(void);
void hgLaunchLogLine(const char* fmt, ...);
void hgLaunchLogStatPath(const char* label, const char* path);
