"""The autosave of the newer build (payload/patches_b3.h) run in Unicorn: python3 tests/emulate_b3.py"""
import json, os, random, struct, sys
from unicorn import *
from unicorn.x86_const import *
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import b3
r = json.load(open(os.path.join(ROOT, 'blobs', 'b3.json')))['assemble']['autosave_every_5_minutes']
S = {k: int(v, 16) for k, v in r['syms'].items()}
HOOK = int(r['hook'], 16)
LINES = b3.assemble('autosave_every_5_minutes', r)
KEEP = [UC_X86_REG_RDI, UC_X86_REG_RSI, UC_X86_REG_RDX, UC_X86_REG_RCX, UC_X86_REG_R8, UC_X86_REG_R9, UC_X86_REG_RBX,
        UC_X86_REG_RBP, UC_X86_REG_R12, UC_X86_REG_R13, UC_X86_REG_R14, UC_X86_REG_R15]
XMM = [globals()['UC_X86_REG_XMM%d' % i] for i in range(16)]
BASE = 0x800000000          # not at its own address: the code must be position-independent
fails = 0


def run(now, nxt, block=None, save_ok=1, mode=0):
    uc = Uc(UC_ARCH_X86, UC_MODE_64)
    done = set()
    for a in [int(l['rva'], 16) for l in LINES] + list(S.values()):
        for pg in (a >> 12, (a + 0x400) >> 12):
            if pg not in done:
                done.add(pg); uc.mem_map(BASE + (pg << 12), 0x1000)
    uc.mem_map(0x20000000, 0x10000); uc.mem_map(0x7f000000, 0x100000)
    q = lambda a, v: uc.mem_write(a, struct.pack('<Q', v))
    d = lambda a, v: uc.mem_write(a, struct.pack('<I', v & 0xffffffff))
    g = lambda a: struct.unpack('<I', uc.mem_read(a, 4))[0]
    for l in LINES: uc.mem_write(BASE + int(l['rva'], 16), bytes.fromhex(l['patch']))
    ST, A, B, V, C, VF = 0x20000000, 0x20001000, 0x20002000, 0x20003000, 0x20004000, 0x20005000
    q(BASE + S['G_STATE'], ST); d(BASE + S['G_TIME'], now); d(ST + 0x1c, nxt); d(ST + 8, mode)
    q(BASE + S['P'], A); q(A + 8, B); q(B, V); q(V + 0x50, VF); uc.mem_write(C + 0x3d4, b'\1')
    if block: uc.mem_write(BASE + S[block], b'\1')
    calls = []

    def hook(u, addr, size, _):
        rv = {BASE + S['F_SLOT']: 7, BASE + S['F_SAVE']: save_ok, VF: C}.get(addr)
        if rv is None: return
        sp = u.reg_read(UC_X86_REG_RSP)
        calls.append((addr, u.reg_read(UC_X86_REG_RDI), sp % 16))
        for k in (UC_X86_REG_RCX, UC_X86_REG_RDX, UC_X86_REG_RSI, UC_X86_REG_RDI, UC_X86_REG_R8, UC_X86_REG_R9, UC_X86_REG_R10, UC_X86_REG_R11):
            u.reg_write(k, random.getrandbits(64))
        for x in XMM: u.reg_write(x, random.getrandbits(128))
        u.reg_write(UC_X86_REG_RAX, rv); u.reg_write(UC_X86_REG_RSP, sp + 8)
        u.reg_write(UC_X86_REG_RIP, struct.unpack('<Q', u.mem_read(sp, 8))[0])
    uc.hook_add(UC_HOOK_CODE, hook)
    for k in KEEP + XMM: uc.reg_write(k, random.getrandbits(64))
    sp = 0x7f080008; uc.reg_write(UC_X86_REG_RSP, sp)
    was = {k: uc.reg_read(k) for k in KEEP + XMM}
    uc.emu_start(BASE + HOOK, BASE + S['RESUME'], count=100000)
    same = all(uc.reg_read(k) == v for k, v in was.items() if k != UC_X86_REG_RBP)
    ok = same and uc.reg_read(UC_X86_REG_RIP) == BASE + S['RESUME'] and uc.reg_read(UC_X86_REG_RSP) == sp - 24 and \
        uc.reg_read(UC_X86_REG_RBP) == sp - 8 and all(c[2] == 8 for c in calls)
    return dict(ok=ok, next=g(ST + 0x1c), saved=[c[1] for c in calls if c[0] == BASE + S['F_SAVE']], slot=g(ST + 0x14), one=g(ST + 0x18), calls=calls)


def check(c, m):
    global fails
    print(('  ok   ' if c else '  FAIL ') + m)
    fails += not c


print('== autosave, newer build, cave ' + r['cave'])
T = 1_000_000
a = run(T, 0); check(a['ok'] and a['next'] == T + 300000 and not a['calls'], 'first call: next save in 5 minutes')
a = run(T, T + 5000); check(a['ok'] and a['next'] == T + 5000 and not a['calls'], 'not due: nothing')
a = run(T, T - 10); check(a['ok'] and a['saved'] == [0x20000000] and a['slot'] == 7 and a['one'] == 1 and a['next'] == T + 300000, 'due: saves into the slot, next in 5 minutes')
a = run(T, T - 10, save_ok=0); check(a['ok'] and a['saved'] and a['next'] == T + 30000, 'save refused: again in 30 seconds')
for b in ('B1', 'B2', 'D1', 'D2'):
    a = run(T, T - 10, block=b); check(a['ok'] and not a['calls'] and a['next'] == T + 30000, f'the game must not save ({b}): again in 30 seconds')
a = run(T, T - 10, mode=1); check(a['ok'] and not a['calls'] and a['next'] == T + 30000, 'a save runs: again in 30 seconds')
print(f'\nFAILS: {fails}')
sys.exit(1 if fails else 0)
