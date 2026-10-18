#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <switch.h>

bool hgConfigEnsureDir(void) {
    fsdevMountSdmc();
    mkdir("sdmc:/switch", 0777);
    mkdir(HG_CONFIG_DIR, 0777);
    return true;
}

bool hgValidateIpv4(const char* host) {
    if (!host || !host[0]) return false;
    unsigned a = 0, b = 0, c = 0, d = 0;
    char tail = 0;
    if (sscanf(host, "%u.%u.%u.%u%c", &a, &b, &c, &d, &tail) != 4) return false;
    return a <= 255 && b <= 255 && c <= 255 && d <= 255;
}

bool hgValidatePortString(const char* text, u16* outPort) {
    if (!text || !text[0] || !outPort) return false;
    char* end = NULL;
    unsigned long v = strtoul(text, &end, 10);
    if (!end || *end != '\0' || v < 1 || v > 65535) return false;
    *outPort = (u16)v;
    return true;
}

bool hgConfigValidate(const HgBridgeConfig* cfg, char* errbuf, size_t errlen) {
    if (!cfg) {
        snprintf(errbuf, errlen, "config missing");
        return false;
    }
    if (!hgValidateIpv4(cfg->host)) {
        snprintf(errbuf, errlen, "invalid IPv4 host");
        return false;
    }
    if (cfg->port < 1) {
        snprintf(errbuf, errlen, "invalid port");
        return false;
    }
    return true;
}

void hgRegexEscapeLiteral(const char* in, char* out, size_t outSize) {
    size_t j = 0;
    if (!in || !out || outSize < 2) return;
    for (size_t i = 0; in[i] && j + 2 < outSize; i++) {
        char ch = in[i];
        if (ch == '.' || ch == '\\' || ch == '^' || ch == '$' || ch == '*' || ch == '+' || ch == '?' || ch == '|' || ch == '(' || ch == ')' || ch == '[' || ch == ']') {
            out[j++] = '\\';
        }
        out[j++] = ch;
    }
    out[j] = '\0';
}

static bool promptText(char* out, size_t outSize, const char* guide, const char* initial) {
    SwkbdConfig kbd;
    Result rc = swkbdCreate(&kbd, 0);
    if (R_FAILED(rc)) return false;
    swkbdConfigMakePresetDefault(&kbd);
    swkbdConfigSetGuideText(&kbd, guide);
    if (initial && initial[0]) swkbdConfigSetInitialText(&kbd, initial);
    swkbdConfigSetStringLenMax(&kbd, outSize - 1);
    char buf[32];
    memset(buf, 0, sizeof(buf));
    rc = swkbdShow(&kbd, buf, sizeof(buf));
    swkbdClose(&kbd);
    if (R_FAILED(rc) || !buf[0]) return false;
    strncpy(out, buf, outSize - 1);
    out[outSize - 1] = '\0';
    return true;
}

bool hgConfigLoad(HgBridgeConfig* out) {
    if (!out) return false;
    memset(out, 0, sizeof(*out));
    strncpy(out->host, "192.168.1.100", sizeof(out->host) - 1);
    out->port = HG_DEFAULT_PORT;
    hgConfigEnsureDir();
    FILE* f = fopen(HG_CONFIG_PATH, "r");
    if (!f) return false;
    char line[128];
    while (fgets(line, sizeof(line), f)) {
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char* key = line;
        char* val = eq + 1;
        size_t n = strlen(val);
        while (n > 0 && (val[n - 1] == '\n' || val[n - 1] == '\r')) val[--n] = '\0';
        if (strcmp(key, "host") == 0 && hgValidateIpv4(val)) strncpy(out->host, val, sizeof(out->host) - 1);
        else if (strcmp(key, "port") == 0) {
            u16 p = 0;
            if (hgValidatePortString(val, &p)) out->port = p;
        }
    }
    fclose(f);
    if (out->port == 0) out->port = HG_DEFAULT_PORT;
    return true;
}

bool hgConfigSave(const HgBridgeConfig* cfg) {
    if (!cfg) return false;
    char err[64];
    if (!hgConfigValidate(cfg, err, sizeof(err))) return false;
    hgConfigEnsureDir();
    FILE* f = fopen(HG_CONFIG_PATH, "w");
    if (!f) return false;
    fprintf(f, "host=%s\nport=%u\n", cfg->host, (unsigned)cfg->port);
    fclose(f);
    return true;
}

bool hgConfigEditConsole(HgBridgeConfig* cfg, char* errbuf, size_t errlen) {
    if (!cfg) return false;
    char host[HG_HOST_MAX];
    strncpy(host, cfg->host, sizeof(host) - 1);
    host[sizeof(host) - 1] = '\0';
    if (promptText(host, sizeof(host), "PC LAN IPv4 for bridge", cfg->host)) {
        if (!hgValidateIpv4(host)) {
            snprintf(errbuf, errlen, "invalid IPv4, kept previous");
            return false;
        }
        strncpy(cfg->host, host, sizeof(cfg->host) - 1);
        cfg->host[sizeof(cfg->host) - 1] = '\0';
    }
    char portBuf[16];
    snprintf(portBuf, sizeof(portBuf), "%u", (unsigned)cfg->port);
    if (promptText(portBuf, sizeof(portBuf), "Bridge port (1-65535)", portBuf)) {
        u16 p = 0;
        if (!hgValidatePortString(portBuf, &p)) {
            snprintf(errbuf, errlen, "invalid port, kept previous");
            return false;
        }
        cfg->port = p;
    }
    if (!hgConfigSave(cfg)) {
        snprintf(errbuf, errlen, "save failed");
        return false;
    }
    return true;
}
