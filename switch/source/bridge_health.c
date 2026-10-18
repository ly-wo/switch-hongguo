#include "bridge_health.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

#ifdef __SWITCH__
#include <fcntl.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include <switch/arm/counter.h>
#include <switch.h>

#define HG_HEALTH_RESP_MAX 4096
#endif

static const char* hgMemFind(const char* hay, size_t hayLen, const char* needle, size_t needleLen) {
    if (!hay || !needle || needleLen == 0 || hayLen < needleLen) return NULL;
    for (size_t i = 0; i + needleLen <= hayLen; i++) {
        if (memcmp(hay + i, needle, needleLen) == 0) return hay + i;
    }
    return NULL;
}

static bool findJsonStringValueBounded(const char* body, size_t bodyLen, const char* key, char* out, size_t outSize) {
    if (!body || !key || !out || outSize < 2 || bodyLen == 0) return false;
    char pattern[64];
    size_t keyLen = strlen(key);
    if (keyLen + 4 >= sizeof(pattern)) return false;
    snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    size_t patternLen = strlen(pattern);
    const char* p = hgMemFind(body, bodyLen, pattern, patternLen);
    if (!p) return false;
    size_t off = (size_t)(p - body) + patternLen;
    while (off < bodyLen && (body[off] == ' ' || body[off] == ':' || body[off] == '\t')) off++;
    if (off >= bodyLen || body[off] != '"') return false;
    off++;
    size_t j = 0;
    while (off < bodyLen && body[off] != '"') {
        if (j + 1 >= outSize) return false;
        out[j++] = body[off++];
    }
    if (off >= bodyLen || body[off] != '"') return false;
    out[j] = '\0';
    return j > 0;
}

static const char* hgFindHttpBody(const char* response, size_t len, size_t* bodyOff) {
    const char* crlf = hgMemFind(response, len, "\r\n\r\n", 4);
    if (crlf) {
        if (bodyOff) *bodyOff = (size_t)(crlf - response) + 4;
        return crlf + 4;
    }
    const char* lf = hgMemFind(response, len, "\n\n", 2);
    if (lf) {
        if (bodyOff) *bodyOff = (size_t)(lf - response) + 2;
        return lf + 2;
    }
    return NULL;
}

bool hgBridgeHealthHttpValid(const char* response, size_t len, char* err, size_t errlen) {
    if (!response || len == 0) {
        snprintf(err, errlen, "empty HTTP response");
        return false;
    }
    size_t lineEnd = 0;
    while (lineEnd < len && response[lineEnd] != '\n') lineEnd++;
    if (lineEnd == 0) {
        snprintf(err, errlen, "bad status line");
        return false;
    }
    char line[128];
    size_t copy = lineEnd < sizeof(line) - 1 ? lineEnd : sizeof(line) - 1;
    memcpy(line, response, copy);
    line[copy] = '\0';
    if (strncmp(line, "HTTP/", 5) != 0) {
        snprintf(err, errlen, "not HTTP");
        return false;
    }
    const char* sp = strchr(line, ' ');
    if (!sp) {
        snprintf(err, errlen, "bad status line");
        return false;
    }
    int status = 0;
    if (sscanf(sp + 1, "%d", &status) != 1 || status != 200) {
        snprintf(err, errlen, "HTTP status %d", status);
        return false;
    }
    size_t bodyOff = 0;
    if (!hgFindHttpBody(response, len, &bodyOff)) {
        snprintf(err, errlen, "no body");
        return false;
    }
    if (bodyOff > len) {
        snprintf(err, errlen, "bad body offset");
        return false;
    }
    const char* body = response + bodyOff;
    size_t bodyLen = len - bodyOff;
    char service[48];
    if (!findJsonStringValueBounded(body, bodyLen, "service", service, sizeof(service))) {
        snprintf(err, errlen, "service field missing");
        return false;
    }
    if (strcmp(service, "hongguo-switch-bridge") != 0) {
        snprintf(err, errlen, "unexpected service");
        return false;
    }
    return true;
}

#ifdef __SWITCH__

static u64 hgMsToTicks(u32 ms) {
    return armNsToTicks((u64)ms * 1000000ULL);
}

static u32 hgTicksToMs(u64 ticks) {
    return (u32)(armTicksToNs(ticks) / 1000000ULL);
}

static u64 hgDeadlineTicks(u32 msFromNow) {
    return armGetSystemTick() + hgMsToTicks(msFromNow);
}

static bool hgTicksExpired(u64 deadline) {
    return armGetSystemTick() >= deadline;
}

static bool hgSelectWait(int fd, bool write, u64 deadline) {
    while (!hgTicksExpired(deadline)) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(fd, &fds);
        struct timeval tv;
        u64 remain = deadline - armGetSystemTick();
        u32 ms = hgTicksToMs(remain);
        if (ms > 400) ms = 400;
        tv.tv_sec = ms / 1000;
        tv.tv_usec = (ms % 1000) * 1000;
        int sel = select(fd + 1, write ? NULL : &fds, write ? &fds : NULL, NULL, &tv);
        if (sel < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (sel > 0 && FD_ISSET(fd, &fds)) return true;
    }
    return false;
}

static int hgSetNonBlock(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags < 0) return -1;
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) return -1;
    return 0;
}

static Result hgWaitConnect(int fd, u64 deadline, int* so_error_out) {
    if (!hgSelectWait(fd, true, deadline)) return MAKERESULT(Module_Libnx, LibnxError_Timeout);
    int so_err = -1;
    socklen_t slen = sizeof(so_err);
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_err, &slen) != 0) {
        if (so_error_out) *so_error_out = errno;
        return MAKERESULT(Module_Libnx, LibnxError_BadInput);
    }
    if (so_error_out) *so_error_out = so_err;
    if (so_err != 0) return MAKERESULT(Module_Libnx, LibnxError_BadInput);
    return 0;
}

static Result hgSendAll(int fd, const char* data, size_t len, u64 deadline) {
    size_t sent = 0;
    while (sent < len) {
        if (hgTicksExpired(deadline)) return MAKERESULT(Module_Libnx, LibnxError_Timeout);
        if (!hgSelectWait(fd, true, deadline)) return MAKERESULT(Module_Libnx, LibnxError_Timeout);
        ssize_t n = send(fd, data + sent, len - sent, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
            return MAKERESULT(Module_Libnx, LibnxError_BadInput);
        }
        if (n == 0) return MAKERESULT(Module_Libnx, LibnxError_BadInput);
        sent += (size_t)n;
    }
    return 0;
}

typedef enum {
    HgRecv_Ok = 0,
    HgRecv_Timeout,
    HgRecv_Error,
    HgRecv_Truncated,
} HgRecvStatus;

static HgRecvStatus hgRecvUntilEof(int fd, char* buf, size_t bufSize, size_t* outLen, u64 deadline) {
    if (!buf || bufSize < 2 || !outLen) return HgRecv_Error;
    memset(buf, 0, bufSize);
    size_t total = 0;
    bool eof = false;

    while (!eof) {
        if (hgTicksExpired(deadline)) return HgRecv_Timeout;
        if (total >= bufSize - 1) return HgRecv_Truncated;
        if (!hgSelectWait(fd, false, deadline)) {
            if (hgTicksExpired(deadline)) return HgRecv_Timeout;
            continue;
        }
        ssize_t n = recv(fd, buf + total, bufSize - 1 - total, 0);
        if (n < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
            return HgRecv_Error;
        }
        if (n == 0) {
            eof = true;
            break;
        }
        total += (size_t)n;
        buf[total] = '\0';
    }

    *outLen = total;
    return total > 0 ? HgRecv_Ok : HgRecv_Error;
}

static void hgHealthCleanup(int* fd, bool* nifm, bool* sock) {
    if (fd && *fd >= 0) {
        close(*fd);
        *fd = -1;
    }
    if (sock && *sock) {
        socketExit();
        *sock = false;
    }
    if (nifm && *nifm) {
        nifmExit();
        *nifm = false;
    }
}

HgBridgeHealthResult hgBridgeHealthCheck(const HgBridgeConfig* cfg) {
    HgBridgeHealthResult out = {0};
    int fd = -1;
    bool nifm = false;
    bool sock = false;

    if (!cfg) {
        snprintf(out.detail, sizeof(out.detail), "no config");
        return out;
    }

    u64 deadline = hgDeadlineTicks(HG_HEALTH_TOTAL_MS);

    Result rc = nifmInitialize(NifmServiceType_User);
    if (R_SUCCEEDED(rc)) nifm = true;

    rc = socketInitializeDefault();
    out.init_rc = rc;
    if (R_FAILED(rc)) {
        snprintf(out.detail, sizeof(out.detail), "socket init 0x%x", rc);
        hgHealthCleanup(&fd, &nifm, &sock);
        return out;
    }
    sock = true;

    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        out.connect_rc = MAKERESULT(Module_Libnx, LibnxError_BadInput);
        snprintf(out.detail, sizeof(out.detail), "socket() errno=%d", errno);
        hgHealthCleanup(&fd, &nifm, &sock);
        return out;
    }

    if (hgSetNonBlock(fd) != 0) {
        out.connect_rc = MAKERESULT(Module_Libnx, LibnxError_BadInput);
        snprintf(out.detail, sizeof(out.detail), "fcntl nonblock errno=%d", errno);
        hgHealthCleanup(&fd, &nifm, &sock);
        return out;
    }

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(cfg->port);
    if (inet_aton(cfg->host, &addr.sin_addr) == 0) {
        out.connect_rc = MAKERESULT(Module_Libnx, LibnxError_BadInput);
        snprintf(out.detail, sizeof(out.detail), "invalid IPv4");
        hgHealthCleanup(&fd, &nifm, &sock);
        return out;
    }

    int c = connect(fd, (struct sockaddr*)&addr, sizeof(addr));
    if (c < 0 && errno != EINPROGRESS && errno != EALREADY && errno != EWOULDBLOCK) {
        out.connect_rc = MAKERESULT(Module_Libnx, LibnxError_BadInput);
        snprintf(out.detail, sizeof(out.detail), "connect errno=%d", errno);
        hgHealthCleanup(&fd, &nifm, &sock);
        return out;
    }
    if (c < 0) {
        int so_err = -1;
        rc = hgWaitConnect(fd, deadline, &so_err);
        out.connect_rc = rc;
        if (R_FAILED(rc)) {
            snprintf(out.detail, sizeof(out.detail), "connect timeout/err so=%d", so_err);
            hgHealthCleanup(&fd, &nifm, &sock);
            return out;
        }
    }

    char req[256];
    int reqLen = snprintf(req, sizeof(req),
                          "GET /api/health HTTP/1.0\r\n"
                          "Host: %s:%u\r\n"
                          "Connection: close\r\n"
                          "\r\n",
                          cfg->host, (unsigned)cfg->port);
    if (reqLen <= 0 || reqLen >= (int)sizeof(req)) {
        out.http_rc = MAKERESULT(Module_Libnx, LibnxError_BadInput);
        snprintf(out.detail, sizeof(out.detail), "request too long");
        hgHealthCleanup(&fd, &nifm, &sock);
        return out;
    }

    rc = hgSendAll(fd, req, (size_t)reqLen, deadline);
    if (R_FAILED(rc)) {
        out.http_rc = rc;
        snprintf(out.detail, sizeof(out.detail), "send incomplete 0x%x", rc);
        hgHealthCleanup(&fd, &nifm, &sock);
        return out;
    }

    char resp[HG_HEALTH_RESP_MAX];
    size_t respLen = 0;
    HgRecvStatus rs = hgRecvUntilEof(fd, resp, sizeof(resp), &respLen, deadline);
    hgHealthCleanup(&fd, &nifm, &sock);

    if (rs == HgRecv_Timeout) {
        out.http_rc = MAKERESULT(Module_Libnx, LibnxError_Timeout);
        snprintf(out.detail, sizeof(out.detail), "recv timeout");
        return out;
    }
    if (rs == HgRecv_Truncated) {
        out.http_rc = MAKERESULT(Module_Libnx, LibnxError_BadInput);
        snprintf(out.detail, sizeof(out.detail), "response too large");
        return out;
    }
    if (rs != HgRecv_Ok) {
        out.http_rc = MAKERESULT(Module_Libnx, LibnxError_BadInput);
        snprintf(out.detail, sizeof(out.detail), "recv error");
        return out;
    }

    char verr[96];
    if (!hgBridgeHealthHttpValid(resp, respLen, verr, sizeof(verr))) {
        out.http_rc = MAKERESULT(Module_Libnx, LibnxError_BadInput);
        snprintf(out.detail, sizeof(out.detail), "%s", verr);
        return out;
    }

    if (hgTicksExpired(deadline)) {
        out.http_rc = MAKERESULT(Module_Libnx, LibnxError_Timeout);
        snprintf(out.detail, sizeof(out.detail), "deadline exceeded");
        return out;
    }

    out.passed = true;
    snprintf(out.detail, sizeof(out.detail), "health OK");
    return out;
}

#endif

#if defined(HG_BRIDGE_HEALTH_HOST_TEST)
#include <assert.h>

static void host_test_valid(void) {
    const char* ok =
        "HTTP/1.0 200 OK\r\nContent-Type: application/json\r\n\r\n"
        "{\"ok\":true,\"service\":\"hongguo-switch-bridge\",\"port\":8765}";
    char err[64];
    assert(hgBridgeHealthHttpValid(ok, strlen(ok), err, sizeof(err)));
}

static void host_test_bad_service(void) {
    const char* bad =
        "HTTP/1.0 200 OK\r\n\r\n{\"ok\":true,\"service\":\"other\",\"port\":1}";
    char err[64];
    assert(!hgBridgeHealthHttpValid(bad, strlen(bad), err, sizeof(err)));
}

static void host_test_bad_status(void) {
    const char* bad = "HTTP/1.0 503 Service Unavailable\r\n\r\n{}";
    char err[64];
    assert(!hgBridgeHealthHttpValid(bad, strlen(bad), err, sizeof(err)));
}

static void host_test_unclosed_quote(void) {
    const char* bad = "HTTP/1.0 200 OK\r\n\r\n{\"service\":\"hongguo-switch-brid";
    char err[64];
    assert(!hgBridgeHealthHttpValid(bad, strlen(bad), err, sizeof(err)));
}

int main(void) {
    host_test_valid();
    host_test_bad_service();
    host_test_bad_status();
    host_test_unclosed_quote();
    return 0;
}
#endif
