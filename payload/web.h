/* web.h -- web UI on http://<PS5 IP>:8095/ (own thread).
 *   GET  /               the page (web_ui.html, built into web_ui.h)
 *   GET  /api/status     JSON: version, game, patches, radio status
 *   GET  /api/patches    JSON {game, build, p: {key: [state, why, with]}}: what became of each patch
 *   GET  /api/config     config.txt as text
 *   POST /api/config     body "key=value" lines: changes those keys in config.txt
 *   GET  /api/log        the end of viree_vi.log
 *   POST /api/radio      ?c=next|prev|pause|resume|start|stop  ?vol=0..100  ?mode=car|always
 *   GET  /api/songs      JSON list of the songs in /data/vi-patch/radio
 *   POST /api/upload     ?folder=&name= body = the file
 *   POST /api/delete     ?folder=&name=
 * Included by main.c after radio.h. */
#include "web_ui.h"

#ifndef XP_WEB_PORT
#define XP_WEB_PORT 8095
#endif
#define XP_WEB_MAX_UPLOAD (512ul * 1024ul * 1024ul)

static volatile uint32_t g_st_pid;
static volatile int g_st_patches;
static volatile int g_web_fd = -1;

static int web_write(int fd, const void *b, size_t n) {
    const char *p = (const char *)b;
    while (n) {
        ssize_t k = write(fd, p, n);
        if (k <= 0) return -1;
        p += k;
        n -= (size_t)k;
    }
    return 0;
}

static void web_reply(int fd, int code, const char *type, const char *body, size_t n) {
    char h[256];
    int hn = snprintf(h, sizeof(h),
                      "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %lu\r\nCache-Control: no-store\r\n"
                      "Connection: close\r\n\r\n",
                      code, code == 200 ? "OK" : code == 404 ? "Not Found" : "Bad Request", type, (unsigned long)n);
    if (web_write(fd, h, (size_t)hn) == 0 && n) web_write(fd, body, n);
}

static void web_text(int fd, int code, const char *t) { web_reply(fd, code, "text/plain; charset=utf-8", t, strlen(t)); }

static int web_hex(int c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* Value of name in a query string, URL-decoded. 1 = found. */
static int web_q(const char *q, const char *name, char *out, size_t n) {
    size_t nl = strlen(name), o = 0;
    while (q && *q) {
        if (!strncmp(q, name, nl) && q[nl] == '=') {
            q += nl + 1;
            while (*q && *q != '&' && o + 1 < n) {
                int a, b;
                if (*q == '%' && (a = web_hex(q[1])) >= 0 && (b = web_hex(q[2])) >= 0) { out[o++] = (char)(a * 16 + b); q += 3; }
                else { out[o++] = *q == '+' ? ' ' : *q; q++; }
            }
            out[o] = 0;
            return 1;
        }
        q = strchr(q, '&');
        if (q) q++;
    }
    out[0] = 0;
    return 0;
}

/* A file or folder name we accept: no path, no hidden names, no control characters. */
static int web_name_ok(const char *s, int empty_ok) {
    if (!*s) return empty_ok;
    if (s[0] == '.' || strlen(s) > 120) return 0;
    for (; *s; s++)
        if ((unsigned char)*s < 32 || *s == '/' || *s == '\\' || *s == ':' || *s == '"') return 0;
    return 1;
}

static int web_file_ok(const char *n) {
    return web_name_ok(n, 0) && (rd_is_audio(n) || !strcasecmp(n, "cover.jpg") || !strcasecmp(n, "cover.png"));
}

/* Changes "key=value" lines of config.txt to the values in body. Only keys already in the file;
 * values only [A-Za-z0-9_.-]. Returns the number of keys changed, -1 if the file can't be written. */
static int cfg_update(const char *body) {
    static char in[32768], out[36000];
    size_t n = 0, o = 0;
    int changed = 0;
    FILE *f;
    pthread_mutex_lock(&g_cfg_mx);
    if (!(f = fopen(XP_CONFIG_PATH, "r"))) { pthread_mutex_unlock(&g_cfg_mx); return -1; }
    n = fread(in, 1, sizeof(in) - 1, f);
    fclose(f);
    in[n] = 0;
    for (char *l = in; *l;) {
        char *e = strchr(l, '\n');
        size_t len = e ? (size_t)(e - l) + 1 : strlen(l);
        char *eq = memchr(l, '=', len);
        int done = 0;
        if (l[0] != '#' && eq && eq > l) {
            size_t kl = (size_t)(eq - l);
            for (const char *b = body; b && *b && !done;) {
                const char *be = strchr(b, '\n');
                size_t bl = be ? (size_t)(be - b) : strlen(b);
                if (bl > kl && !strncmp(b, l, kl) && b[kl] == '=') {
                    char v[32];
                    size_t vl = 0;
                    for (const char *p = b + kl + 1; p < b + bl && vl < sizeof(v) - 1; p++)
                        if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') ||
                            *p == '_' || *p == '.' || *p == '-')
                            v[vl++] = *p;
                    v[vl] = 0;
                    if (vl && o + kl + vl + 2 < sizeof(out)) {
                        size_t ol = (size_t)(eq + 1 - l);
                        char *oe = memchr(eq + 1, '\n', len - ol);
                        size_t cur = oe ? (size_t)(oe - eq - 1) : len - ol;
                        if (cur != vl || memcmp(eq + 1, v, vl)) changed++;
                        memcpy(out + o, l, kl + 1);
                        o += kl + 1;
                        memcpy(out + o, v, vl);
                        o += vl;
                        out[o++] = '\n';
                        done = 1;
                    }
                }
                b = be ? be + 1 : NULL;
            }
        }
        if (!done && o + len < sizeof(out)) { memcpy(out + o, l, len); o += len; }
        l += len;
    }
    if (changed) {
        if (!(f = fopen(XP_CONFIG_PATH ".tmp", "w"))) { pthread_mutex_unlock(&g_cfg_mx); return -1; }
        fwrite(out, 1, o, f);
        fclose(f);
        rename(XP_CONFIG_PATH ".tmp", XP_CONFIG_PATH);
    }
    pthread_mutex_unlock(&g_cfg_mx);
    return changed;
}

static void cfg_set(const char *key, const char *val) {
    char b[96];
    snprintf(b, sizeof(b), "%s=%s\n", key, val);
    cfg_update(b);
}

/* Applies radio keys of a config body right away. */
static void web_radio_keys(const char *body) {
    const char *p;
    char c[32];
    if ((p = strstr(body, "radio_volume=")) && (p == body || p[-1] == '\n')) {
        uint32_t v = (uint32_t)strtoul(p + 13, NULL, 10);
        g_radio_vol = v > 100 ? 100 : v;
        snprintf(c, sizeof(c), "vol %u", g_radio_vol);
        rd_cmd(c);
    }
    if ((p = strstr(body, "radio_mode=")) && (p == body || p[-1] == '\n')) {
        g_radio_mode = !strncmp(p + 11, "always", 6);
        rd_cmd(rd_always() ? "mode always" : "mode car");
    }
    if ((p = strstr(body, "radio_station=")) && (p == body || p[-1] == '\n')) {
        uint32_t on = p[14] == '1';
        if (on != g_station) {
            g_station = on;
            if (on && g_radio && g_st_pid && st_wanted()) rd_start("station on"); /* off: st_tick starts it again */
        }
    }
    if ((p = strstr(body, "custom_radio=")) && (p == body || p[-1] == '\n')) {
        uint32_t on = p[13] == '1';
        if (on != g_radio) {
            g_radio = on;
            if (on) { if (g_st_pid) rd_start("web UI"); }
            else rd_cmd("stop");
        }
    }
}

static size_t json_str(char *o, size_t n, const char *s) {
    size_t k = 0;
    if (n < 3) return 0;
    o[k++] = '"';
    for (; *s && k + 8 < n; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { o[k++] = '\\'; o[k++] = (char)c; }
        else if (c < 32) k += (size_t)snprintf(o + k, n - k, "\\u%04x", c);
        else o[k++] = (char)c;
    }
    o[k++] = '"';
    o[k] = 0;
    return k;
}

static void web_status(int fd) {
    char rs[400], js[1200], t[500];
    size_t k;
    int run = rd_running();
    if (run) rd_status(rs, sizeof(rs));
    else rs[0] = 0;
    json_str(t, sizeof(t), rs);
    k = (size_t)snprintf(js, sizeof(js),
                         "{\"version\":\"%s\",\"game\":%d,\"build\":%d,\"game_version\":\"%s\",\"patches\":%d,\"radio_on\":%u,\"station\":\"%s\",\"radio_running\":%d,"
                         "\"songs\":%d,\"radio\":%s,\"weather_lock\":\"%s\",\"snow\":%u}",
                         XP_VERSION, g_st_pid ? 1 : 0, g_st_pid ? g_build : 0, g_st_pid ? g_game_ver : "", g_st_patches, g_radio, g_st_pid || !g_station ? st_text() : "waiting", run, rd_music(), t, wx_lock_name(g_wx_lock),
                         g_snow);
    web_reply(fd, 200, "application/json", js, k);
}

/* state: off, wait (no game yet), on, skip; restart (saved after the game started, not in the game yet), stays (turned
 * off after the game started, still in the game). The page has the words. */
static void web_patches(int fd) {
    static char js[8192]; /* one web thread */
    uint8_t on[XP_GROUP_COUNT];
    struct patch_state plan[XP_GROUP_COUNT];
    int game = g_st_pid != 0, build = game ? g_build : 0;
    size_t k = (size_t)snprintf(js, sizeof(js), "{\"game\":%d,\"build\":%d,\"p\":{", game, build);
    /* what config.txt says now: the main thread reads the patch keys again only when a game starts */
    uint8_t want[XP_GROUP_COUNT];
    int pro = (int)g_pro_auto, hz60 = g_refresh_hz == 60, rain = (int)g_rain, water = (int)g_water, stuck = (int)g_stuck, foc = (int)g_focus, own = g_markov || g_wx_lock;
    char line[256], *eq;
    FILE *f;
    memcpy(want, g_on, sizeof(want));
    pthread_mutex_lock(&g_cfg_mx);
    if ((f = fopen(XP_CONFIG_PATH, "r"))) {
        while (fgets(line, sizeof(line), f)) {
            int g;
            if (line[0] == '#' || !(eq = strchr(line, '='))) continue;
            *eq++ = 0;
            if (!strcmp(line, "pro_auto")) pro = atoi(eq) != 0;
            else if (!strcmp(line, "leonida_weather_fix")) stuck = atoi(eq) != 0;
            else if (!strcmp(line, "max_focus_save")) foc = atoi(eq) != 0;
            else if (!strcmp(line, "rain_fix")) rain = atoi(eq) != 0;
            else if (!strcmp(line, "water_sun_fix")) water = atoi(eq) != 0;
            else if (!strcmp(line, "refresh_hz")) hz60 = !strncmp(eq, "60", 2) || eq[0] == '0';
            else if ((g = group_index(line)) >= 0) want[g] = atoi(eq) != 0;
        }
        fclose(f);
    }
    pthread_mutex_unlock(&g_cfg_mx);
    effective_from(want, pro, on, 0, plan);
    for (uint32_t i = 0; i < XP_GROUP_COUNT && k < sizeof(js) - 300; i++) {
        const struct patch_state *s = &plan[i];
        const char *st;
        if (!game) st = s->st == PS_SKIP ? "skip" : on[i] ? "wait" : "off";
        else if (!build) { st = on[i] || s->st == PS_SKIP ? "skip" : "off"; k += (size_t)snprintf(js + k, sizeof(js) - k, "\"%s\":[\"%s\",\"build\",\"\"],", XP_GROUPS[i].key, st); continue; }
        else if (g_ps[i].st == PS_ON) { s = &g_ps[i]; st = on[i] ? "on" : "stays"; }
        else if (s->st == PS_SKIP) st = "skip";
        else if (!on[i]) st = "off";
        else if (g_ps[i].st == PS_SKIP && strcmp(g_ps[i].why, "conflict")) { s = &g_ps[i]; st = "skip"; }
        else st = "restart";
        k += (size_t)snprintf(js + k, sizeof(js) - k, "\"%s\":[\"%s\",\"%s\",\"%s\"],", XP_GROUPS[i].key, st,
                              s->why ? s->why : "", s->with ? s->with : "");
    }
    int run = game && build, nob = game && !build, no_ws = run && !ws.done && ws.tries >= WS_TELL;
    k += (size_t)snprintf(js + k, sizeof(js) - k, "\"rain_fix\":[\"%s\",\"%s\",\"\"],\"water_sun_fix\":[\"%s\",\"%s\",\"\"],",
                          !rain ? "off" : nob ? "skip" : run && rf.on ? "on" : "wait",
                          !rain ? "" : nob ? "build" : run && !rf.on ? "tables" : "",
                          !water ? "off" : nob || no_ws ? "skip" : run && ws.done ? "on" : "wait",
                          !water ? "" : nob ? "build" : no_ws ? "shader" : run && !ws.done ? "search" : "");
    k += (size_t)snprintf(js + k, sizeof(js) - k, "\"leonida_weather_fix\":[\"%s\",\"%s\",\"%s\"],",
                          !stuck ? "off" : nob || own ? "skip" : run && wf.on ? "on" : "wait",
                          !stuck ? "" : nob ? "build" : own ? "conflict" : run && !wf.on ? "tables" : "",
                          stuck && !nob && own ? g_markov ? "weather_markov" : "weather_lock" : "");
    int same = run && fs.pid == (uint32_t)g_st_pid, undo = same && !foc && (fs_bk.have[0] || fs_bk.have[1]), bad = same && (fs.stop || fs_hold || (fs.said & 2 && !(fs.at[0] && fs.at[1])));
    k += (size_t)snprintf(js + k, sizeof(js) - k, "\"max_focus_save\":[\"%s\",\"%s\",\"\"],",
                          foc ? nob || bad ? "skip" : same && fs.top[0] && fs.top[1] ? "on" : "wait" : undo ? bad ? "skip" : fs.did[0] || fs.did[1] ? "off" : "wait" : "off",
                          foc ? nob ? "build" : bad ? "stats" : "" : undo ? bad ? "stats" : fs.did[0] || fs.did[1] ? "undone" : "undo" : "");
    const char *h = game && build ? g_hz_why : "wait";
    int hz_on = !strcmp(h, "on"), hz_wait = !strcmp(h, "wait"), was_off = !strcmp(h, "off"), off = hz60;
    k += (size_t)snprintf(js + k, sizeof(js) - k, "\"refresh_hz\":[\"%s\",\"%s\",\"\"]}}",
                          off ? (hz_on ? "stays" : "off") : hz_on ? "on" : was_off ? "restart" : hz_wait && !(game && !build) ? "wait" : "skip",
                          game && !build ? "build" : hz_on || hz_wait || was_off ? "" : h);
    web_reply(fd, 200, "application/json", js, k);
}

static void web_log(int fd) {
    static char b[32768];
    size_t n = 0;
    FILE *f = fopen(XP_LOG_PATH, "r");
    if (f) {
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fseek(f, sz > (long)sizeof(b) ? sz - (long)sizeof(b) : 0, SEEK_SET);
        n = fread(b, 1, sizeof(b), f);
        fclose(f);
    }
    web_reply(fd, 200, "text/plain; charset=utf-8", b, n);
}

static void web_config(int fd) {
    static char b[32768];
    size_t n = 0;
    FILE *f;
    pthread_mutex_lock(&g_cfg_mx);
    if ((f = fopen(XP_CONFIG_PATH, "r"))) { n = fread(b, 1, sizeof(b), f); fclose(f); }
    pthread_mutex_unlock(&g_cfg_mx);
    web_reply(fd, 200, "text/plain; charset=utf-8", b, n);
}

/* Songs: root of the radio folder and one level of subfolders. */
static void web_songs(int fd) {
    static char b[65536];
    size_t k = 0;
    DIR *d = opendir(XP_RADIO_DIR);
    struct dirent *e;
    b[k++] = '[';
    while (d && (e = readdir(d)) && k < sizeof(b) - 1200) {
        char sub[512];
        struct stat st;
        if (e->d_name[0] == '.') continue;
        snprintf(sub, sizeof(sub), XP_RADIO_DIR "/%s", e->d_name);
        if (rd_is_audio(e->d_name)) {
            k += (size_t)snprintf(b + k, sizeof(b) - k, "%s{\"folder\":\"\",\"name\":", k > 1 ? "," : "");
            k += json_str(b + k, sizeof(b) - k, e->d_name);
            b[k++] = '}';
        } else if (!stat(sub, &st) && S_ISDIR(st.st_mode)) {
            DIR *d2 = opendir(sub);
            struct dirent *e2;
            while (d2 && (e2 = readdir(d2)) && k < sizeof(b) - 1200) {
                if (e2->d_name[0] == '.' || !web_file_ok(e2->d_name)) continue;
                k += (size_t)snprintf(b + k, sizeof(b) - k, "%s{\"folder\":", k > 1 ? "," : "");
                k += json_str(b + k, sizeof(b) - k, e->d_name);
                k += (size_t)snprintf(b + k, sizeof(b) - k, ",\"name\":");
                k += json_str(b + k, sizeof(b) - k, e2->d_name);
                b[k++] = '}';
            }
            if (d2) closedir(d2);
        }
    }
    if (d) closedir(d);
    b[k++] = ']';
    web_reply(fd, 200, "application/json", b, k);
}

static int web_path(const char *q, char *path, size_t n, char *name, size_t nn) {
    char folder[128];
    web_q(q, "folder", folder, sizeof(folder));
    web_q(q, "name", name, nn);
    if (!web_name_ok(folder, 1) || !web_file_ok(name)) return -1;
    mkdir("/data/vi-patch", 0777);
    mkdir(XP_RADIO_DIR, 0777);
    if (folder[0]) {
        snprintf(path, n, XP_RADIO_DIR "/%s", folder);
        mkdir(path, 0777);
        snprintf(path, n, XP_RADIO_DIR "/%s/%s", folder, name);
    } else snprintf(path, n, XP_RADIO_DIR "/%s", name);
    return 0;
}

/* Body bytes already read are in pre (np bytes). */
static void web_upload(int fd, const char *q, const char *pre, size_t np, unsigned long len) {
    static char buf[65536];
    char path[400], tmp[420], name[128];
    unsigned long got = 0;
    FILE *f;
    if (web_path(q, path, sizeof(path), name, sizeof(name))) { web_text(fd, 400, "bad name (mp3 flac ogg wav, cover.jpg/png)"); return; }
    if (!len || len > XP_WEB_MAX_UPLOAD) { web_text(fd, 400, "bad size"); return; }
    snprintf(tmp, sizeof(tmp), "%s.part", path);
    if (!(f = fopen(tmp, "wb"))) { web_text(fd, 400, "cannot write"); return; }
    if (np > len) np = len;
    if (np) fwrite(pre, 1, np, f);
    got = np;
    while (got < len) {
        size_t want = len - got < sizeof(buf) ? (size_t)(len - got) : sizeof(buf);
        ssize_t r = read(fd, buf, want);
        if (r <= 0 || fwrite(buf, 1, (size_t)r, f) != (size_t)r) break;
        got += (unsigned long)r;
    }
    fclose(f);
    if (got != len) { remove(tmp); web_text(fd, 400, "upload cut off"); return; }
    rename(tmp, path);
    logmsg("INFO", "web: uploaded %s (%lu bytes)", path, len);
    web_text(fd, 200, "ok");
}

static void web_radio(int fd, const char *q) {
    char v[32];
    if (web_q(q, "vol", v, sizeof(v))) {
        char b[48];
        uint32_t n = (uint32_t)strtoul(v, NULL, 10);
        g_radio_vol = n > 100 ? 100 : n;
        snprintf(b, sizeof(b), "vol %u", g_radio_vol);
        rd_cmd(b);
        snprintf(b, sizeof(b), "%u", g_radio_vol);
        cfg_set("radio_volume", b);
    } else if (web_q(q, "mode", v, sizeof(v))) {
        g_radio_mode = !strcmp(v, "always");
        rd_cmd(rd_always() ? "mode always" : "mode car");
        cfg_set("radio_mode", g_radio_mode ? "always" : "car");
    } else if (web_q(q, "c", v, sizeof(v))) {
        if (!strcmp(v, "start")) {
            if (!g_radio) { g_radio = 1; cfg_set("custom_radio", "1"); }
            if (rd_start("web UI")) { web_text(fd, 400, "radio not started: see the log"); return; }
        } else if (!strcmp(v, "next") || !strcmp(v, "prev") || !strcmp(v, "pause") || !strcmp(v, "resume") ||
                   !strcmp(v, "stop"))
            rd_cmd(v);
        else { web_text(fd, 400, "bad command"); return; }
    } else { web_text(fd, 400, "bad request"); return; }
    web_text(fd, 200, "ok");
}

static void web_handle(int fd) {
    static char req[16384];
    char *hend = NULL, *q, *path, *sp;
    size_t n = 0;
    unsigned long clen = 0;
    struct timeval tv = { 10, 0 };
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    while (n < sizeof(req) - 1) {
        ssize_t r = read(fd, req + n, sizeof(req) - 1 - n);
        if (r <= 0) break;
        n += (size_t)r;
        req[n] = 0;
        if ((hend = strstr(req, "\r\n\r\n"))) break;
    }
    if (!hend) { web_text(fd, 400, "bad request"); return; }
    *hend = 0;
    for (char *h = req; (h = strstr(h, "\r\n")); h += 2)
        if (!strncasecmp(h + 2, "Content-Length:", 15)) { clen = strtoul(h + 17, NULL, 10); break; }
    char *body = hend + 4;
    size_t have = n - (size_t)(body - req);
    if (!(sp = strchr(req, ' '))) { web_text(fd, 400, "bad request"); return; }
    *sp = 0;
    path = sp + 1;
    if ((sp = strchr(path, ' '))) *sp = 0;
    if ((q = strchr(path, '?'))) *q++ = 0;
    int post = !strcmp(req, "POST") || !strcmp(req, "PUT");

    if (post && !strcmp(path, "/api/upload")) { web_upload(fd, q, body, have, clen); return; }
    if (post && clen && clen < sizeof(req) - (size_t)(body - req)) { /* small body: read it all */
        while (have < clen) {
            ssize_t r = read(fd, body + have, clen - have);
            if (r <= 0) break;
            have += (size_t)r;
        }
        body[have] = 0;
    } else body[0] = 0;

    if (!strcmp(path, "/") || !strcmp(path, "/index.html"))
        web_reply(fd, 200, "text/html; charset=utf-8", XP_WEB_HTML, sizeof(XP_WEB_HTML) - 1);
    else if (!strcmp(path, "/icon-180.png") || !strcmp(path, "/apple-touch-icon.png") || !strcmp(path, "/favicon.ico"))
        web_reply(fd, 200, "image/png", (const char *)XP_WEB_ICON180, sizeof(XP_WEB_ICON180));
    else if (!strcmp(path, "/icon-512.png")) web_reply(fd, 200, "image/png", (const char *)XP_WEB_ICON512, sizeof(XP_WEB_ICON512));
    else if (!strcmp(path, "/manifest.json"))
        web_reply(fd, 200, "application/manifest+json", XP_WEB_MANIFEST, sizeof(XP_WEB_MANIFEST) - 1);
    else if (!strcmp(path, "/api/status")) web_status(fd);
    else if (!strcmp(path, "/api/patches")) web_patches(fd);
    else if (!strcmp(path, "/api/log")) web_log(fd);
    else if (!strcmp(path, "/api/songs")) web_songs(fd);
    else if (!strcmp(path, "/api/config") && !post) web_config(fd);
    else if (!strcmp(path, "/api/config")) {
        char m[64];
        int c = cfg_update(body);
        if (c < 0) { web_text(fd, 400, "config.txt not writable"); return; }
        web_radio_keys(body);
        g_cfg_ms = 0; /* weather_snow / weather_lock: re-read within 0.5 s */
        snprintf(m, sizeof(m), c ? "Sparat (%d ändrade)" : "Inget ändrat", c);
        web_text(fd, 200, m);
    } else if (post && !strcmp(path, "/api/radio")) web_radio(fd, q);
    else if (post && !strcmp(path, "/api/delete")) {
        char p2[400], name[128];
        if (web_path(q, p2, sizeof(p2), name, sizeof(name)) || remove(p2)) web_text(fd, 400, "not deleted");
        else { logmsg("INFO", "web: deleted %s", p2); web_text(fd, 200, "ok"); }
    } else web_text(fd, 404, "not found");
}

static void *web_thread(void *arg) {
    int ls = (int)(intptr_t)arg;
    while (g_running) {
        int fd = accept(ls, NULL, NULL);
        if (fd < 0) { usleep(100000); continue; }
        web_handle(fd);
        close(fd);
    }
    return NULL;
}

#ifndef XP_WEB_BIND_TRIES
#define XP_WEB_BIND_TRIES 20
#endif
static int web_start(void) {
    struct sockaddr_in a;
    int one = 1, ls = socket(AF_INET, SOCK_STREAM, 0);
    pthread_t th;
    if (ls < 0) return -1;
    setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(XP_WEB_PORT);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    /* a replaced older ELF may still hold the port for a moment while it ends: up to 10 s */
    int tries = 0;
    while (bind(ls, (struct sockaddr *)&a, sizeof(a)) && ++tries < XP_WEB_BIND_TRIES) usleep(500000);
    if (tries >= XP_WEB_BIND_TRIES || listen(ls, 8) || pthread_create(&th, NULL, web_thread, (void *)(intptr_t)ls)) {
        logmsg("WARN", "web UI: port %u busy after %d tries, no web UI", XP_WEB_PORT, tries);
        close(ls);
        return -1;
    }
    pthread_detach(th);
    g_web_fd = ls;
    logmsg("OK", "web UI on port %u (http://<PS5 IP>:%u/)", XP_WEB_PORT, XP_WEB_PORT);
    return 0;
}
