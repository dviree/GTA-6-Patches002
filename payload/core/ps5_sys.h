/* ps5_sys.h -- PS5 system primitives: instance lock, logging, notifications, proc I/O. */
#ifndef PS5_SYS_H
#define PS5_SYS_H

#include <stdint.h>

#define MAX_EBOOTS 8

struct eboot_proc {
    uint32_t pid;
    char     titleid[16];
};

void          ps5_sys_init_clock(void);
unsigned long elapsed_ms(void);
void          ps5_log_open(const char *log_dir, const char *log_path);
/* 1 when a process (or its thread) other than this one has this name, e.g. "ps5-fg-ng.elf" */
#ifndef XP_PROC_NAME
#define XP_PROC_NAME  "vireevi.elf"  /* PS5 Payload Manager lists only names that end in .elf under active processes */
#endif
void          ps5_set_name(const char *name);
int           ps5_proc_named(const char *name);
void          ps5_sys_cleanup(void);

void notify(const char *fmt, ...);
void notify_raw(const char *fmt, ...);

int lock_instance(const char *proc_name, uint16_t lock_port, int *replaced);
int eboot_base(uint32_t pid, uint64_t *base);
int list_eboot_procs(struct eboot_proc out[MAX_EBOOTS], unsigned *count);

#endif /* PS5_SYS_H */
