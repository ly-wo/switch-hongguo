#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <switch/types.h>

#define HG_CONFIG_DIR "sdmc:/switch/hongguo-switch"
#define HG_CONFIG_PATH HG_CONFIG_DIR "/bridge.cfg"
#define HG_DEFAULT_PORT 8765
#define HG_HOST_MAX 64

typedef struct {
    char host[HG_HOST_MAX];
    u16 port;
} HgBridgeConfig;

bool hgConfigEnsureDir(void);
bool hgConfigLoad(HgBridgeConfig* out);
bool hgConfigSave(const HgBridgeConfig* cfg);
bool hgValidateIpv4(const char* host);
bool hgValidatePortString(const char* text, u16* outPort);
bool hgConfigValidate(const HgBridgeConfig* cfg, char* errbuf, size_t errlen);
void hgRegexEscapeLiteral(const char* in, char* out, size_t outSize);
bool hgConfigEditConsole(HgBridgeConfig* cfg, char* errbuf, size_t errlen);
