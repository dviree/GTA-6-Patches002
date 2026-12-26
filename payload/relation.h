/* Jason and Lucia's relationship: only read, for the log. Max Relationship (a cave in the game) raises the score only
 * while the story has not broken or locked it and only up to the story's own ceiling; this tells which of them it was
 * when the level falls. The block and its fields: as that patch reads them (GTA6-PS5-Web-Trainer, z777za). */
#define RL_PTR_RVA (B3 ? 0x0c282b30u : 0x0c31f340u)
static struct { uint32_t pid; unsigned long next; int32_t score, top; uint32_t state, step; } rl;

static void relation_tick(uint32_t pid, uint64_t base, unsigned long now) {
    uint64_t p = 0;
    int32_t score, top;
    uint32_t state, step;
    uint8_t b[0x1c];
    if (rl.pid != pid) { memset(&rl, 0, sizeof rl); rl.pid = pid; rl.score = -1; rl.next = now + 60000ul; }
    if (now < rl.next) return;
    rl.next = now + 5000ul;
    if (rd(pid, base + RL_PTR_RVA, &p, 8) || !p || p & 7 || rd(pid, p + 0x17c, b, sizeof b)) return;
    memcpy(&score, b, 4);
    memcpy(&top, b + 0xc, 4);
    memcpy(&state, b + 0x14, 4);
    memcpy(&step, b + 0x18, 4);
    if (score < 0 || score > 100) return;
    if (score == rl.score && top == rl.top && state == rl.state && step == rl.step) return;
    logmsg("INFO", "relationship: score %d (was %d), story ceiling %d, broken %u, locked %u, step %u", score, rl.score, top,
           state & 0xffu, state >> 8 & 0xffu, step);
    rl.score = score; rl.top = top; rl.state = state; rl.step = step;
}
