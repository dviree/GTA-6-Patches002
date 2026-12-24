/* update.h -- auto update through itsPLK's PS5 Payload Manager (Payload API v1,
 * Payload Manager 0.6.5+, see PAYLOAD_API.md in itsPLK/ps5-payload-manager).
 *
 * When the ELF was installed from our source in Payload Manager, it asks the
 * manager (http://127.0.0.1:8084/api/v1/) whether a newer version is in the
 * catalog. If so it lets the manager download it (checksum checked by the
 * manager), starts the new copy and exits; the new copy takes over the lock.
 * Only when no game is attached: at start and then every 6 hours.
 * auto_update=0 in the config turns it off. Included by main.c. */
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>

#define XP_PLDMGR_ID "viree-vi" /* catalog id in repo.json (main branch); an installed copy finds updates only under its id */
#ifndef XP_PLDMGR_PORT
#define XP_PLDMGR_PORT 8084
#endif
#define XP_UPDATE_EVERY_MS (6ul * 3600ul * 1000ul)

/* Sends a request to Payload Manager; out gets headers + body. Returns bytes read or -1. */
static int pm_request(const char *method, const char *path, int timeout_s, char *out, size_t out_size) {
    struct sockaddr_in addr;
    struct timeval tv;
    char req[256];
    size_t total = 0;
    ssize_t r;
    int n, fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    tv.tv_sec = timeout_s;
    tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(XP_PLDMGR_PORT);
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) { close(fd); return -1; }
    n = snprintf(req, sizeof(req),
                 "%s /api/v1/%s HTTP/1.1\r\nHost: 127.0.0.1:%d\r\n"
                 "X-PLDMGR-Request: 1\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",
                 method, path, XP_PLDMGR_PORT);
    if (n <= 0 || (size_t)n >= sizeof(req) || write(fd, req, (size_t)n) != n) { close(fd); return -1; }
    while (total + 1 < out_size && (r = read(fd, out + total, out_size - 1 - total)) > 0) total += (size_t)r;
    out[total] = 0;
    close(fd);
    return (int)total;
}

/* Value start of "key" in a JSON text, or NULL. */
static const char *pm_val(const char *js, const char *key) {
    char k[64];
    const char *p;
    snprintf(k, sizeof(k), "\"%s\"", key);
    if (!(p = strstr(js, k))) return NULL;
    p += strlen(k);
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    if (*p != ':') return NULL;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    return p;
}

static int pm_true(const char *js, const char *key) {
    const char *v = js ? pm_val(js, key) : NULL;
    return v && !strncmp(v, "true", 4);
}

/* Copies a JSON string value (no escapes in versions/error codes). */
static void pm_str(const char *js, const char *key, char *out, size_t n) {
    const char *v = js ? pm_val(js, key) : NULL;
    size_t i = 0;
    out[0] = 0;
    if (!v || *v != '"') return;
    for (v++; *v && *v != '"' && i + 1 < n; v++) out[i++] = *v;
    out[i] = 0;
}

static const char *pm_body(const char *resp) {
    const char *b = strstr(resp, "\r\n\r\n");
    return b ? b + 4 : NULL;
}

/* Returns 1 when a new copy was started (this copy should exit), else 0. */
static int pm_self_update(void) {
    static char buf[16384];
    char ver[32], err[32];
    const char *b;

    if (pm_request("GET", "info", 5, buf, sizeof(buf)) <= 0 || !(b = pm_body(buf))) {
        logmsg("INFO", "update: Payload Manager not running (port %d); no auto update", XP_PLDMGR_PORT);
        return 0;
    }
    if (!pm_true(b, "enabled")) {
        logmsg("INFO", "update: Payload API is off in Payload Manager settings; no auto update");
        return 0;
    }
    if (pm_request("GET", "status?id=" XP_PLDMGR_ID, 30, buf, sizeof(buf)) <= 0 || !(b = pm_body(buf))) {
        logmsg("WARN", "update: status request failed");
        return 0;
    }
    if (!pm_true(b, "installed")) {
        logmsg("INFO", "update: not installed from our source in Payload Manager; no auto update");
        return 0;
    }
    pm_str(b, "latest_version", ver, sizeof(ver));
    if (!pm_true(b, "update_available")) {
        logmsg("INFO", "update: up to date%s%s%s", ver[0] ? " (" : "", ver, ver[0] ? ")" : "");
        return 0;
    }
    if (strstr(b, "\"updatable\":false") || strstr(b, "\"updatable\": false")) {
        pm_str(b, "reason", err, sizeof(err));
        logmsg("INFO", "update: %s available but not updatable (%s)", ver, err);
        return 0;
    }
    logmsg("INFO", "update: %s available, downloading through Payload Manager", ver);
    notify_raw("VIREE VI | updating to %s, wait before you start the game", ver);
    if (pm_request("POST", "update?id=" XP_PLDMGR_ID, 120, buf, sizeof(buf)) <= 0 || !(b = pm_body(buf)) || !pm_true(b, "ok")) {
        pm_str(b ? b : "", "error", err, sizeof(err));
        logmsg("WARN", "update: update failed (%s)", err[0] ? err : "no answer");
        return 0;
    }
    if (!pm_true(b, "updated")) {
        logmsg("INFO", "update: nothing to update");
        return 0;
    }
    pm_str(b, "version", ver, sizeof(ver));
    if (pm_request("POST", "launch?id=" XP_PLDMGR_ID, 30, buf, sizeof(buf)) <= 0 || !(b = pm_body(buf)) || !pm_true(b, "ok")) {
        pm_str(b ? b : "", "error", err, sizeof(err));
        logmsg("WARN", "update: %s installed but launch failed (%s); it runs at the next start", ver, err[0] ? err : "no answer");
        notify_raw("VIREE VI | %s installed, start it again", ver);
        return 0;
    }
    logmsg("OK", "update: %s installed and started; this copy exits", ver);
    notify_raw("VIREE VI | updated to %s", ver);
    return 1;
}
