#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <switch.h>

void hgFormatHosVersion(char* out, size_t outSize);
const char* hgAppletTypeName(AppletType type);
bool hgAppletAllowsWebLaunch(AppletType type);
bool hgAppletAllowsSoftwareKeyboard(AppletType type);
bool hgHosShowsBrowserCompatWarning(void);
