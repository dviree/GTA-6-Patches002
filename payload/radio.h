/* radio.h -- Custom radio: your own music while you drive.
 *
 * Uses VI-Patch's radio player (vi-radio.elf by ZiZc3 and lowbit, MP3 / FLAC /
 * OGG / WAV decoders from dr_libs and stb_vorbis), embedded unmodified in
 * third_party/vi_radio_elf.h. The same player GTAVI CustomPatch v1.6.0 embeds.
 * It runs as its own process (sent to the ELF loader on 127.0.0.1:9021), plays
 * through its speaker service in SceShellUI and reads GTA VI's memory itself:
 * with radio_mode=car it only plays while you sit in a vehicle.
 *   music:   /data/vi-patch/radio/ (subfolders = playlists) or USB:/radio/
 *   control: UDP 127.0.0.1:9112 (next, prev, pause, resume, vol N, mode car|always, status, stop)
 * Without a file tv.txt in the music folder the player does not use its speaker service: it hands
 * the music to VI-Patch's own code in the game, which this ELF does not have, and nothing is heard.
 * So tv.txt is there while the player starts (it looks once) and gone again after, for VI-Patch.
 * The player plays next to the game, so set the game radio to Off while it plays. With radio_station=1
 * the music is a station on the radio wheel instead (station.h).
 * Included by main.c. */
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>

#include "third_party/vi_radio_elf.h"
#ifndef XP_ST_ANY_BASE
#define XP_ST_ANY_BASE 0 /* the player works with the game at 0x400000 only */
#endif

#ifndef XP_RADIO_DIR
#define XP_RADIO_DIR "/data/vi-patch/radio"
#endif
#ifndef XP_RADIO_USB
#define XP_RADIO_USB "/mnt/usb%d/radio"
#endif
#ifndef XP_LOADER_PORT
#define XP_LOADER_PORT 9021
#endif
#ifndef XP_RADIO_CTL_PORT
#define XP_RADIO_CTL_PORT 9112
#endif
#ifndef XP_RADIO_LOCK_PORT
#define XP_RADIO_LOCK_PORT 9118
#endif
#define XP_RADIO_DELAY_MS 15000ul

#define XP_RADIO_REPORT_MS 30000ul
#define XP_RADIO_TV XP_RADIO_DIR "/tv.txt"

#include "station.h"

static struct { uint32_t pid; int started, own_tv; unsigned long t0; } rdo; /* started: 1, 2 = as a station */

/* The player finds out itself whether you sit in a vehicle, but only knows where to look on the
 * older build. On the newer one mode=car would stay silent for good. */
static int rd_always(void) { return g_radio_mode || B3 || st_wanted(); }

static int rd_is_audio(const char *n) {
    const char *d = strrchr(n, '.');
    return d && (!strcasecmp(d, ".mp3") || !strcasecmp(d, ".flac") || !strcasecmp(d, ".wav") || !strcasecmp(d, ".ogg"));
}

/* Songs in a folder and its subfolders (one level, like the player). */
static int rd_count(const char *p, int depth) {
    DIR *d = opendir(p);
    struct dirent *e;
    int n = 0;
    while (d && (e = readdir(d))) {
        char sub[512];
        struct stat st;
        if (e->d_name[0] == '.') continue;
        if (rd_is_audio(e->d_name)) { n++; continue; }
        snprintf(sub, sizeof(sub), "%s/%s", p, e->d_name);
        if (depth && !stat(sub, &st) && S_ISDIR(st.st_mode)) n += rd_count(sub, depth - 1);
    }
    if (d) closedir(d);
    return n;
}

static int rd_music(void) {
    int n = rd_count(XP_RADIO_DIR, 1);
    for (int u = 0; u < 8; u++) {
        char p[64];
        snprintf(p, sizeof(p), XP_RADIO_USB, u);
        n += rd_count(p, 1);
    }
    return n;
}

static void rd_addr(struct sockaddr_in *a, uint16_t port) {
    memset(a, 0, sizeof(*a));
    a->sin_family = AF_INET;
    a->sin_port = htons(port);
    a->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
}

/* The player holds UDP 127.0.0.1:9118 while it runs. */
static int rd_running(void) {
    struct sockaddr_in a;
    int s = socket(AF_INET, SOCK_DGRAM, 0), busy;
    if (s < 0) return 0;
    rd_addr(&a, XP_RADIO_LOCK_PORT);
    busy = bind(s, (struct sockaddr *)&a, sizeof(a)) != 0;
    close(s);
    return busy;
}

static void rd_cmd(const char *cmd) {
    struct sockaddr_in a;
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return;
    rd_addr(&a, XP_RADIO_CTL_PORT);
    sendto(s, cmd, strlen(cmd), 0, (struct sockaddr *)&a, sizeof(a));
    close(s);
}

/* "playing 3/12 vol 70 mode car <title>" from the player, or "" when it doesn't answer. */
static void rd_status(char *out, size_t n) {
    struct sockaddr_in a;
    struct timeval tv = { 0, 300000 };
    ssize_t r = -1;
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    out[0] = 0;
    if (s < 0) return;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    rd_addr(&a, XP_RADIO_CTL_PORT);
    if (sendto(s, "status", 6, 0, (struct sockaddr *)&a, sizeof(a)) == 6) r = recv(s, out, n - 1, 0);
    out[r > 0 ? r : 0] = 0;
    close(s);
}

/* radio.txt of the player: our mode / volume, shuffle on, playing right away; other lines kept. */
static void rd_write_txt(void) {
    char buf[2048], out[2400];
    size_t n = 0, o = 0;
    FILE *f;
    mkdir("/data/vi-patch", 0777);
    mkdir(XP_RADIO_DIR, 0777);
    if ((f = fopen(XP_RADIO_DIR "/radio.txt", "r"))) { n = fread(buf, 1, sizeof(buf) - 1, f); fclose(f); }
    buf[n] = 0;
    o = (size_t)snprintf(out, sizeof(out),
                         "# Written by VIREE VI (config.txt: custom_radio, radio_volume, radio_mode)\n"
                         "mode=%s\nvolume=%u\nautostart=1\n", rd_always() ? "always" : "car", g_radio_vol);
    for (char *l = buf; *l && o < sizeof(out) - 300;) {
        char *e = strchr(l, '\n');
        size_t len = e ? (size_t)(e - l) + 1 : strlen(l);
        if (strncmp(l, "mode=", 5) && strncmp(l, "volume=", 7) && strncmp(l, "autostart=", 10) && l[0] != '#' &&
            len < 200) {
            memcpy(out + o, l, len);
            o += len;
            if (out[o - 1] != '\n') out[o++] = '\n';
        }
        l += len;
    }
    if (!strstr(out, "\nshuffle=")) o += (size_t)snprintf(out + o, sizeof(out) - o, "shuffle=1\n");
    if ((f = fopen(XP_RADIO_DIR "/radio.txt", "w"))) { fwrite(out, 1, o, f); fclose(f); }
}

/* Sends an ELF to the ELF loader on 127.0.0.1:9021. 0 = all of it sent. */
static int xp_to_loader(const unsigned char *b, size_t n) {
    struct sockaddr_in a;
    size_t off = 0;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    rd_addr(&a, XP_LOADER_PORT);
    if (s < 0 || connect(s, (struct sockaddr *)&a, sizeof(a))) { if (s >= 0) close(s); return -1; }
    while (off < n) {
        ssize_t k = write(s, b + off, n - off);
        if (k <= 0) break;
        off += (size_t)k;
    }
    close(s);
    return off == n ? 0 : -1;
}

/* station on the newer build: the copy with that build's addresses */
static int rd_to_loader(int station) {
    uint8_t *b;
    int r = -1;
    if (!station || !B3) return xp_to_loader(vi_radio_elf, vi_radio_elf_len);
    if (!(b = (uint8_t *)malloc(vi_radio_elf_len))) return -1;
    memcpy(b, vi_radio_elf, vi_radio_elf_len);
    if (!st_player3(b, vi_radio_elf_len)) r = xp_to_loader(b, vi_radio_elf_len);
    free(b);
    return r;
}

/* our own tv.txt (from this start, or left by an ELF that was closed hard), not one the user made */
static int rd_our_tv(void) {
    char l[16] = { 0 };
    FILE *f = fopen(XP_RADIO_TV, "r");
    if (!f) return 0;
    if (!fgets(l, sizeof(l), f)) l[0] = 0;
    fclose(f);
    return !strncmp(l, "VIREE VI", 8);
}

/* Starts (or restarts, so new songs are found) the player. 0 = sent to the loader. */
static int rd_start(const char *why) {
    int songs, station = st_wanted();
    if (!g_radio) { logmsg("INFO", "radio: custom_radio=0 (off)"); return -1; }
    mkdir("/data/vi-patch", 0777);
    mkdir(XP_RADIO_DIR, 0777);
    if (!(songs = rd_music())) {
        logmsg("INFO", "radio: no music in " XP_RADIO_DIR " or USB:/radio, player not started");
        return -1;
    }
    if (rd_running()) {
        unsigned long t = elapsed_ms();
        rd_cmd("stop");
        while (rd_running() && elapsed_ms() - t < 2000ul) usleep(50000);
    }
    rd_write_txt();
    if (station) { /* no tv.txt: the player gives the music to the code in the game */
        rdo.own_tv = 0;
        if (rd_our_tv()) remove(XP_RADIO_TV);
        else if (!access(XP_RADIO_TV, F_OK)) logmsg("WARN", "radio station: " XP_RADIO_TV " (not ours) keeps the music out of the game: remove it");
    } else if (access(XP_RADIO_TV, F_OK)) {
        FILE *f = fopen(XP_RADIO_TV, "w");
        if (f) { fputs("VIREE VI: play through the speaker service\n", f); fclose(f); rdo.own_tv = 1; }
        else logmsg("WARN", "radio: " XP_RADIO_TV " cannot be written: the player will be silent");
    }
    if (B3 && !g_radio_mode && !station) logmsg("INFO", "radio: newer game update: the player can't see vehicles there, it plays everywhere");
    if (rd_to_loader(station)) {
        FILE *f = fopen(XP_DATA_DIR "/vi-radio.elf", "wb");
        if (f) { fwrite(vi_radio_elf, 1, vi_radio_elf_len, f); fclose(f); }
        logmsg("WARN", "radio: ELF loader 127.0.0.1:%u not reachable: send " XP_DATA_DIR "/vi-radio.elf yourself", XP_LOADER_PORT);
        return -1;
    }
    logmsg("OK", "radio: player started (%s, %d songs, mode %s, volume %u)", why, songs, station ? "station" : rd_always() ? "always" : "car",
           g_radio_vol);
    rdo.t0 = elapsed_ms() | 1ul;
    return 0;
}

/* Some time after a start: what the player says itself, into our log. */
static void rd_report(void) {
    char l[200], keep[12][200], st[256];
    int n = 0;
    FILE *f = fopen(XP_RADIO_DIR "/radio.log", "r");
    while (f && fgets(l, sizeof(l), f)) {
        l[strcspn(l, "\r\n")] = 0;
        if (l[0]) memcpy(keep[n++ % 12], l, sizeof(l));
    }
    if (f) fclose(f);
    rd_status(st, sizeof(st));
    logmsg(st[0] ? "INFO" : "WARN", "radio: player %s", st[0] ? st : "does not answer");
    for (int i = n > 12 ? n - 12 : 0; i < n; i++) logmsg("INFO", "radio.log: %s", keep[i % 12]);
    if (rdo.own_tv) { remove(XP_RADIO_TV); rdo.own_tv = 0; }
}

/* Once per game, 15 s after attach: (re)start the player. */
static void radio_tick(uint32_t pid, uint64_t base, unsigned long now) {
    int again = st_tick(pid, base, now);
    if (rdo.t0 && now - rdo.t0 >= XP_RADIO_REPORT_MS && now >= rdo.t0) { rdo.t0 = 0; rd_report(); }
    if (rdo.pid != pid) { rdo.pid = pid; rdo.started = 0; }
    if (again && rdo.started && g_radio) rd_start(st_wanted() ? "station on" : "station off");
    if (rdo.started || now - g_attach_ms < XP_RADIO_DELAY_MS) return;
    rdo.started = 1;
    if (g_radio) rd_start("game start");
}
