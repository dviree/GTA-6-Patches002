/* logrot.h -- the log of the last run is kept: viree_vi.log -> viree_vi-prev.log at each start, and when that run did
 * not end with the end line (the console or the ELF went down, or a newer ELF took over) its last lines are copied to
 * the top of the new log. Plain C, no PS5 headers (tests/payload_host.c runs it). */
#ifndef XP_LOGROT_H
#define XP_LOGROT_H

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define XP_LOG_END "== end: the ELF stopped cleanly =="
#define XP_LOG_TAIL_LINES 12

/* `prev` = log_path with ".log" replaced by "-prev.log" (or "-prev" added) */
static inline void xp_log_prev_path(const char *log_path, char *prev, size_t cap) {
    size_t n = strlen(log_path);
    if (n > 4 && !strcmp(log_path + n - 4, ".log"))
        snprintf(prev, cap, "%.*s-prev.log", (int)(n - 4), log_path);
    else
        snprintf(prev, cap, "%s-prev", log_path);
}

/* Moves the old log to prev; its last lines (oldest first) into tail when it did not end cleanly. summary: one line
 * about the last run. Returns 1 = the last run ended cleanly, 0 = not, -1 = no earlier log. */
static inline int xp_log_rotate(const char *log_path, char tail[XP_LOG_TAIL_LINES][256], int *ntail, char *summary, size_t cap) {
    char prev[256], ring[XP_LOG_TAIL_LINES][256], line[512];
    int n = 0, clean = 0;
    *ntail = 0;
    if (cap) summary[0] = 0;
    FILE *f = fopen(log_path, "r");
    if (!f) return -1;
    while (fgets(line, sizeof line, f)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        if (!l) continue;
        snprintf(ring[n % XP_LOG_TAIL_LINES], sizeof ring[0], "%s", line);
        n++;
        clean = strstr(line, XP_LOG_END) != NULL;
    }
    fclose(f);
    xp_log_prev_path(log_path, prev, sizeof prev);
    remove(prev);
    rename(log_path, prev);
    if (cap)
        snprintf(summary, cap, clean ? "the last run ended cleanly (its log: %s)"
                                     : "the last run did NOT end cleanly: the console or this ELF went down, or a newer "
                                       "ELF took over (its log: %s). Its last lines:", prev);
    if (!clean)
        for (int i = n > XP_LOG_TAIL_LINES ? n - XP_LOG_TAIL_LINES : 0; i < n; i++)
            snprintf(tail[(*ntail)++], 256, "%s", ring[i % XP_LOG_TAIL_LINES]);
    return clean;
}

/* The data folder's name up to v2.0.1 -> the new one, with the settings and logs in it. Nothing is done when the new
 * folder exists. 1 = moved, 0 = nothing to move, -1 = failed. */
static inline int xp_move_old_data(const char *old_dir, const char *new_dir, const char *old_log, const char *new_log) {
    char a[256], b[256], pa[256], pb[256];
    if (!access(new_dir, F_OK) || access(old_dir, F_OK)) return 0;
    if (rename(old_dir, new_dir)) return -1;
    snprintf(a, sizeof a, "%s%s", new_dir, old_log);
    snprintf(b, sizeof b, "%s%s", new_dir, new_log);
    xp_log_prev_path(a, pa, sizeof pa);
    xp_log_prev_path(b, pb, sizeof pb);
    rename(a, b);
    rename(pa, pb);
    return 1;
}

#endif
