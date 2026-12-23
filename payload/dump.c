/* dump.c -- one-time helper, not part of the release: copies the running game's code to a file on the console, so the
 * older build can be compared with the newer one (tools/match_builds.py). Only reads the game. Send it before the game
 * starts; it takes the place of the normal ELF, so the code is copied without our patches in it. */
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "core/ps5_sys.h"
#include "core/proc_io.h"

#define OUT_PATH "/data/gtavi_xml/text-002.bin"
#define TMP_PATH OUT_PATH ".part"
#define TEXT_LEN 0x08f692dcu
#define CHUNK    0x10000u

int main(void) {
    static uint8_t buf[CHUNK];
    static const uint8_t STOCK[8] = { 0xe9, 0x4b, 0xe8, 0xff, 0xff, 0xcc, 0xcc, 0xcc }; /* Skip intro logos' place */
    int replaced = 0;
    uint32_t pid = 0;
    uint64_t base = 0;

    ps5_set_name(XP_PROC_NAME);
    ps5_sys_init_clock();
    mkdir("/data/gtavi_xml", 0777);
    if (lock_instance("GTAVI_XML", 47981, &replaced) != 0) {
        notify_raw("GTAVI code copy | another instance is running: stop it first");
        return 1;
    }
    notify_raw("GTAVI code copy | ready: start the game");
    for (int i = 0; i < 900 && !pid; i++) {
        struct eboot_proc procs[MAX_EBOOTS];
        unsigned count = 0;
        if (!list_eboot_procs(procs, &count))
            for (unsigned k = 0; k < count; k++)
                if (!strcmp(procs[k].titleid, "PPSA38500")) pid = procs[k].pid;
        if (!pid) sleep(1);
    }
    if (!pid) { notify_raw("GTAVI code copy | game not seen in 15 min: ended"); ps5_sys_cleanup(); return 1; }
    sleep(15);
    if (eboot_base(pid, &base) || !base || proc_read(pid, base + 0x04477f50u, buf, 8)) {
        notify_raw("GTAVI code copy | cannot read the game");
        ps5_sys_cleanup();
        return 1;
    }
    if (memcmp(buf, STOCK, 8)) {
        notify_raw("GTAVI code copy | not the 002 build, or patches are on: nothing copied");
        ps5_sys_cleanup();
        return 1;
    }
    FILE *f = fopen(TMP_PATH, "wb");
    int bad = !f;
    for (uint32_t a = 0; !bad && a < TEXT_LEN; a += CHUNK) {
        uint32_t n = TEXT_LEN - a < CHUNK ? TEXT_LEN - a : CHUNK;
        bad = proc_read(pid, base + a, buf, n) || fwrite(buf, 1, n, f) != n;
    }
    if (f && fclose(f)) bad = 1;
    if (!bad) bad = rename(TMP_PATH, OUT_PATH);
    if (bad) unlink(TMP_PATH);
    notify_raw(bad ? "GTAVI code copy | failed" : "GTAVI code copy | done: " OUT_PATH);
    ps5_sys_cleanup();
    return bad ? 1 : 0;
}
