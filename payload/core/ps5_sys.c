/* ps5_sys.c -- PS5 daemon system helpers (lock port, logging, notifications, process I/O).
 * Zero SIGSTOP/SIGCONT or invasive ptrace freezes; uses DMAP ptwalk_write + mdbg. */
#define _DEFAULT_SOURCE
#include "ps5_sys.h"
#include "proc_io.h"
#include "ptwalk.h"
#include "logrot.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>

#ifndef HOST_TEST
#include <sys/sysctl.h>
#include <sys/syscall.h>
#include <sys/user.h>
#include <ps5/kernel.h>
#include <ps5/klog.h>
#include <ps5/mdbg.h>
#endif

#define PID_PATH     "/data/viree_vi/xmlpatch.pid"
#define APP_INFO_LEN 0x100

typedef struct notify_request {
    char useless1[45];
    char message[3075];
} notify_request_t;

#ifndef HOST_TEST
int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);
int sceKernelGetAppInfo(pid_t pid, void *info);
#endif

static FILE           *g_log;
static struct timespec g_t0;
static int             g_lock = -1;
static pthread_mutex_t g_log_mtx = PTHREAD_MUTEX_INITIALIZER;

void ps5_sys_init_clock(void) {
    clock_gettime(CLOCK_MONOTONIC, &g_t0);
}

unsigned long elapsed_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (unsigned long)((long long)(t.tv_sec - g_t0.tv_sec) * 1000 +
                           (t.tv_nsec - g_t0.tv_nsec) / 1000000);
}

void ps5_log_open(const char *log_dir, const char *log_path) {
    mkdir(log_dir, 0777);
    pthread_mutex_lock(&g_log_mtx);
    if (g_log) {
        fclose(g_log);
        g_log = NULL;
    }
    char summary[300], tail[XP_LOG_TAIL_LINES][256];
    int ntail = 0;
    int last = xp_log_rotate(log_path, tail, &ntail, summary, sizeof summary);
    g_log = fopen(log_path, "w");
    pthread_mutex_unlock(&g_log_mtx);
    if (last >= 0) {
        logmsg(last ? "INFO" : "WARN", "%s", summary);
        pthread_mutex_lock(&g_log_mtx);
        for (int i = 0; g_log && i < ntail; i++) fprintf(g_log, "    | %s\n", tail[i]);
        if (g_log) { fflush(g_log); fsync(fileno(g_log)); }
        pthread_mutex_unlock(&g_log_mtx);
    }
}

void ps5_sys_cleanup(void) {
    logmsg("INFO", XP_LOG_END);
    if (g_lock >= 0) {
        close(g_lock);
        g_lock = -1;
    }
    pthread_mutex_lock(&g_log_mtx);
    if (g_log) {
        fclose(g_log);
        g_log = NULL;
    }
    pthread_mutex_unlock(&g_log_mtx);
}

void logmsg(const char *lvl, const char *fmt, ...) {
    char msg[384];
    unsigned long ms = elapsed_ms();
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    pthread_mutex_lock(&g_log_mtx);
    if (g_log) {
        time_t t = time(NULL);
        struct tm tm;
        char clock[16] = "--:--:--";
        if (t > 0 && localtime_r(&t, &tm)) strftime(clock, sizeof clock, "%H:%M:%S", &tm);
        fprintf(g_log, "%s [%4lu.%03lu] %-4s %s\n", clock, ms / 1000, ms % 1000, lvl, msg);
        fflush(g_log);
        fsync(fileno(g_log));
    }
    pthread_mutex_unlock(&g_log_mtx);

#ifndef HOST_TEST
    klog_printf("[custompatch] %s %s\n", lvl, msg);
#else
    fprintf(stderr, "[custompatch] %s %s\n", lvl, msg);
#endif
}

static void send_notification(const char *prefix, const char *fmt, va_list ap) {
    notify_request_t req;
    memset(&req, 0, sizeof(req));
    int plen = snprintf(req.message, sizeof(req.message), "%s", prefix);
    if (plen >= 0 && (size_t)plen < sizeof(req.message))
        vsnprintf(req.message + plen, sizeof(req.message) - (size_t)plen, fmt, ap);
    logmsg("NOTE", "%s", req.message);
#ifndef HOST_TEST
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
#endif
}

void notify(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    send_notification("VIREE VI: ", fmt, ap);
    va_end(ap);
}

void notify_raw(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    send_notification("", fmt, ap);
    va_end(ap);
}

static void write_pid_file(void) {
#ifndef HOST_TEST
    FILE *f = fopen(PID_PATH, "w");
    if (f) {
        fprintf(f, "%ld\n", (long)getpid());
        fclose(f);
    }
#endif
}

static void stop_old_instance(const char *proc_name, int sig) {
#ifndef HOST_TEST
    pid_t me = getpid();
    FILE *f = fopen(PID_PATH, "r");
    if (f) {
        long p = 0;
        if (fscanf(f, "%ld", &p) == 1 && p > 0 && p != (long)me)
            kill((pid_t)p, sig);
        fclose(f);
    }
    {
        int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
        size_t size = 0;
        uint8_t *buf, *ptr;
        if (!sysctl(mib, 4, NULL, &size, NULL, 0) && size > 0 && (buf = malloc(size))) {
            if (!sysctl(mib, 4, buf, &size, NULL, 0)) {
                for (ptr = buf; ptr < buf + size;) {
                    struct kinfo_proc *ki = (struct kinfo_proc *)ptr;
                    if (ki->ki_structsize <= 0)
                        break;
                    ptr += ki->ki_structsize;
                    if (ki->ki_pid > 0 && ki->ki_pid != me &&
                        (!strcmp(ki->ki_tdname, proc_name) || !strcmp(ki->ki_comm, proc_name) ||
                         !strncmp(ki->ki_comm, "GTAVI_XML", 9) ||
                         !strncmp(ki->ki_tdname, "GTAVI_XML", 9) ||
                         !strcmp(ki->ki_tdname, XP_PROC_NAME) ||
                         !strcmp(ki->ki_tdname, "VIREE VI") ||          /* our name up to v2.0.10 */
                         !strcmp(ki->ki_tdname, "gta patch dviree"))) /* our names up to v2.0.1 */
                        kill(ki->ki_pid, sig);
                }
            }
            free(buf);
        }
    }
#else
    (void)proc_name;
    (void)sig;
#endif
}

/* the name PS5 Payload Manager shows under active processes (same call as FGNG) */
void ps5_set_name(const char *name) {
#ifndef HOST_TEST
    (void)syscall(SYS_thr_set_name, -1, name);
#else
    (void)name;
#endif
}

int ps5_proc_named(const char *name) {
#ifndef HOST_TEST
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t size = 0;
    uint8_t *buf, *ptr;
    int found = 0;
    pid_t me = getpid();
    if (sysctl(mib, 4, NULL, &size, NULL, 0) || !size || !(buf = malloc(size + size / 4))) return 0;
    size += size / 4;
    if (!sysctl(mib, 4, buf, &size, NULL, 0))
        for (ptr = buf; ptr < buf + size && !found;) {
            struct kinfo_proc *ki = (struct kinfo_proc *)ptr;
            if (ki->ki_structsize <= 0) break;
            ptr += ki->ki_structsize;
            found = ki->ki_pid > 0 && ki->ki_pid != me &&
                    (!strncmp(ki->ki_comm, name, sizeof ki->ki_comm - 1) || !strncmp(ki->ki_tdname, name, sizeof ki->ki_tdname - 1));
        }
    free(buf);
    return found;
#else
    (void)name;
    return 0;
#endif
}

int lock_instance(const char *proc_name, uint16_t lock_port, int *replaced) {
    struct sockaddr_in sa;
    int attempt;

    *replaced = 0;
    g_lock = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_lock < 0)
        return 0;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(lock_port);
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (!bind(g_lock, (struct sockaddr *)&sa, sizeof(sa))) {
        write_pid_file();
        return 0;
    }

    stop_old_instance(proc_name, SIGTERM);
    for (attempt = 0; attempt < 26; attempt++) {
        if (attempt == 20)
            stop_old_instance(proc_name, SIGKILL);
        usleep(50000);
        if (!bind(g_lock, (struct sockaddr *)&sa, sizeof(sa))) {
            *replaced = 1;
            write_pid_file();
            return 0;
        }
    }

    close(g_lock);
    g_lock = -1;
    return -1;
}

int proc_read(uint32_t pid, uint64_t addr, uint8_t *out, uint32_t len) {
#ifndef HOST_TEST
    return mdbg_copyout((pid_t)pid, (intptr_t)addr, out, len) ? -1 : 0;
#else
    (void)pid; (void)addr; (void)out; (void)len;
    return -1;
#endif
}

int proc_write(uint32_t pid, uint64_t addr, const uint8_t *data, uint32_t len) {
#ifndef HOST_TEST
    if (!mdbg_copyin((pid_t)pid, data, (intptr_t)addr, len))
        return 0;
    if ((kernel_get_fw_version() & 0xffff0000u) >= 0x08400000u) {
        int rc = ptwalk_write(pid, addr, data, len);
        if (rc == PTWALK_OK)
            return 0;
        logmsg("WARN", "DMAP write failed (rc %d)", rc);
    }
    return -1;
#else
    (void)pid; (void)addr; (void)data; (void)len;
    return -1;
#endif
}

int proc_write_rw(uint32_t pid, uint64_t addr, const void *data, uint32_t len) {
#ifndef HOST_TEST
    return mdbg_copyin((pid_t)pid, data, (intptr_t)addr, len) ? -1 : 0;
#else
    (void)pid; (void)addr; (void)data; (void)len;
    return -1;
#endif
}

int region_clean_or_matches(const uint8_t *cur, const uint8_t *want, size_t len) {
    size_t i;
    int all_zero = 1;
    int all_cc = 1;
    if (!memcmp(cur, want, len))
        return 1;
    for (i = 0; i < len; i++) {
        if (cur[i] != 0x00u) all_zero = 0;
        if (cur[i] != 0xccu) all_cc = 0;
    }
    return all_zero || all_cc;
}

int eboot_base(uint32_t pid, uint64_t *base) {
#ifndef HOST_TEST
    uint32_t handle;
    intptr_t b;
    if (kernel_dynlib_handle((pid_t)pid, "eboot.bin", &handle))
        return -1;
    b = kernel_dynlib_mapbase_addr((pid_t)pid, handle);
    if (b <= 0)
        return -1;
    *base = (uint64_t)b;
    return 0;
#else
    (void)pid; (void)base;
    return -1;
#endif
}

#ifndef HOST_TEST
static int find_titleid(const uint8_t *info, size_t len, char out[16]) {
    size_t i, k;
    for (i = 0; i + 9 <= len; i++) {
        for (k = 0; k < 9; k++) {
            uint8_t c = info[i + k];
            if (k < 4 ? (c < 'A' || c > 'Z') : (c < '0' || c > '9'))
                break;
        }
        if (k == 9 && (i + 9 == len || info[i + 9] < '0' || info[i + 9] > '9')) {
            memcpy(out, info + i, 9);
            out[9] = 0;
            return 0;
        }
    }
    snprintf(out, 16, "?");
    return -1;
}
#endif

int list_eboot_procs(struct eboot_proc out[MAX_EBOOTS], unsigned *count) {
#ifndef HOST_TEST
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t size = 0;
    uint8_t *buf, *p;
    uint8_t info[APP_INFO_LEN];
    *count = 0;
    if (sysctl(mib, 4, NULL, &size, NULL, 0) || !(buf = malloc(size)))
        return -1;
    if (sysctl(mib, 4, buf, &size, NULL, 0)) {
        free(buf);
        return -1;
    }
    for (p = buf; p < buf + size && *count < MAX_EBOOTS;) {
        struct kinfo_proc *ki = (struct kinfo_proc *)p;
        if (ki->ki_structsize <= 0)
            break;
        p += ki->ki_structsize;
        if (strncmp(ki->ki_comm, "eboot.bin", 9) || ki->ki_pid <= 0)
            continue;
        memset(info, 0, sizeof(info));
        if (sceKernelGetAppInfo(ki->ki_pid, info))
            continue;
        out[*count].pid = (uint32_t)ki->ki_pid;
        find_titleid(info, sizeof(info), out[*count].titleid);
        (*count)++;
    }
    free(buf);
    return 0;
#else
    (void)out;
    *count = 0;
    return 0;
#endif
}
