#include "web_launcher.h"
#include "launch_log.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static void setErr(HgWebLaunchResult* out, const char* msg) {
    if (!out) return;
    snprintf(out->last_error, sizeof(out->last_error), "%s", msg ? msg : "");
}

static void setErrResult(HgWebLaunchResult* out, const char* step, Result rc) {
    if (out) out->show_result = rc;
    char buf[96];
    snprintf(buf, sizeof(buf), "%s: 0x%x", step, rc);
    setErr(out, buf);
    if (hgLaunchLogOk()) hgLaunchLogLine("%s rc=0x%x", step, rc);
}

static void logHtmlSupportHint(HgWebLaunchResult* out) {
    const char* hbl = "sdmc:/atmosphere/hbl_html";
    const char* urls = "sdmc:/atmosphere/hbl_html/accessible-urls";
    const char* urlsTxt = "sdmc:/atmosphere/hbl_html/accessible-urls/accessible-urls.txt";
    hgLaunchLogStatPath("hbl_html", hbl);
    hgLaunchLogStatPath("accessible-urls", urls);
    hgLaunchLogStatPath("accessible-urls.txt", urlsTxt);

    struct stat st;
    if (stat(hbl, &st) != 0 || stat(urls, &st) != 0) {
        setErr(out, "Atmosphere hbl_html whitelist may be missing; webPageCreate needs host Application + HtmlDocument or hbl_html (see launch.log)");
    }
}

HgWebLaunchResult hgLaunchBridgeWeb(const HgBridgeConfig* cfg) {
    HgWebLaunchResult out = {0};
    out.show_result = 0xFFFFFFFF;
    char verr[64];
    memset(verr, 0, sizeof(verr));
    if (!cfg || !hgConfigValidate(cfg, verr, sizeof(verr))) {
        setErr(&out, verr[0] ? verr : "invalid bridge config");
        hgLaunchLogLine("config validate failed: %s", out.last_error);
        return out;
    }

    char esc[HG_HOST_MAX * 2];
    hgRegexEscapeLiteral(cfg->host, esc, sizeof(esc));

    char url[160];
    snprintf(url, sizeof(url), "http://%s:%u/", cfg->host, (unsigned)cfg->port);

    char whitelist[192];
    snprintf(whitelist, sizeof(whitelist), "^http://%s:%u/.*", esc, (unsigned)cfg->port);

    hgLaunchLogLine("target url=%s", url);
    logHtmlSupportHint(&out);

    WebCommonConfig config;
    WebCommonReply reply;
    memset(&config, 0, sizeof(config));
    memset(&reply, 0, sizeof(reply));

    hgLaunchLogLine("before webPageCreate");
    Result rc = webPageCreate(&config, url);
    out.show_result = rc;
    hgLaunchLogLine("after webPageCreate rc=0x%x", rc);
    if (R_FAILED(rc)) {
        setErrResult(&out, "webPageCreate", rc);
        return out;
    }

    hgLaunchLogLine("before webConfigSetWhitelist");
    rc = webConfigSetWhitelist(&config, whitelist);
    hgLaunchLogLine("after webConfigSetWhitelist rc=0x%x", rc);
    if (R_FAILED(rc)) {
        setErrResult(&out, "webConfigSetWhitelist", rc);
        return out;
    }
    hgLaunchLogLine("before webConfigSetPointer");
    rc = webConfigSetPointer(&config, true);
    hgLaunchLogLine("after webConfigSetPointer rc=0x%x", rc);
    if (R_FAILED(rc)) {
        setErrResult(&out, "webConfigSetPointer", rc);
        return out;
    }
    hgLaunchLogLine("before webConfigSetLeftStickMode");
    rc = webConfigSetLeftStickMode(&config, WebLeftStickMode_Cursor);
    hgLaunchLogLine("after webConfigSetLeftStickMode rc=0x%x", rc);
    if (R_FAILED(rc)) {
        setErrResult(&out, "webConfigSetLeftStickMode", rc);
        return out;
    }
    hgLaunchLogLine("before webConfigSetTouchEnabledOnContents");
    rc = webConfigSetTouchEnabledOnContents(&config, true);
    hgLaunchLogLine("after webConfigSetTouchEnabledOnContents rc=0x%x", rc);
    if (R_FAILED(rc)) {
        setErrResult(&out, "webConfigSetTouchEnabledOnContents", rc);
        return out;
    }
    hgLaunchLogLine("before webConfigSetFooter");
    rc = webConfigSetFooter(&config, true);
    hgLaunchLogLine("after webConfigSetFooter rc=0x%x", rc);
    if (R_FAILED(rc)) {
        setErrResult(&out, "webConfigSetFooter", rc);
        return out;
    }

    out.launched = true;
    hgLaunchLogLine("before webConfigShow");
    out.show_attempted = true;
    rc = webConfigShow(&config, &reply);
    out.show_result = rc;
    out.show_ok = R_SUCCEEDED(rc);
    hgLaunchLogLine("after webConfigShow rc=0x%x", rc);
    if (R_FAILED(rc)) {
        setErrResult(&out, "webConfigShow", rc);
        return out;
    }

    WebExitReason reason = WebExitReason_UnknownE;
    rc = webReplyGetExitReason(&reply, &reason);
    if (R_SUCCEEDED(rc)) out.exit_reason = reason;
    hgLaunchLogLine("exitReason=0x%x getExitRc=0x%x", (unsigned)reason, rc);
    if (reason == WebExitReason_ErrorDialog) setErr(&out, "WebApplet error dialog");
    return out;
}
