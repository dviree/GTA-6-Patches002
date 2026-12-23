#!/usr/bin/env python3
"""Compare what the ELF assumes about the game's snow, weather and clock data between the two builds, and find the
forecast function in the newer one. Only reads both files.

  python3 check_layout.py eboot-002.bin eboot-003.bin        (match_builds.py must lie next to it)"""
import bisect
import collections
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from match_builds import moved, text  # noqa: E402

FORECAST = 0x053bb0f0
CLOCK, CLOCK3 = 0x0dce66e0, 0x0dc02a30
# groups of offsets inside one object: (older globals that lead to it, offsets, how many others must be close by)
GROUPS = {
    'SnowManager': ((0x0d6663e8,), (0x220, 0x240, 0x2b0, 0x31f, 0x320, 0x3f0, 0x810, 0x840), 2),
    'snow amount': ((0x0d796a18, 0x0d796a38), (0x128, 0x12c), 9),
    'precipitation': ((0x0d42bcc0, 0x0d42bcbc), (0x240, 0x1f0), 9),     # 0x240 = size of one entry
}
NEAR = 0x300
LEAD = [(16, 8), (12, 8), (8, 12), (5, 16), (8, 4)]     # bytes compared before and after the number


def locate(a, b, p):
    """The one place in b whose code around the 4 bytes at p is the same as in a."""
    lo, hi = max(0, p - 0x600000), min(len(b), p + 0x600000)
    for l, r in LEAD:
        left, right = a[p - l:p], a[p + 4:p + 4 + r]
        hit, n = None, 0
        k, d = (left, l) if l >= r else (right, -4)
        i = b.find(k, lo, hi)
        while i >= 0 and n < 2:
            q = i + d
            if b[q - l:q] == left and b[q + 4:q + 4 + r] == right:
                hit, n = q, n + 1
            i = b.find(k, i + 1, hi)
        if n == 1:
            return hit
    return None


def near(sorted_list, p, d):
    i = bisect.bisect_left(sorted_list, p - d)
    return i < len(sorted_list) and sorted_list[i] <= p + d


def main():
    a, va = text(sys.argv[1], True)
    b, vb = text(sys.argv[2])
    if va or vb or a[0x04477f50:0x04477f55] != b'\xe9\x4b\xe8\xff\xff':
        sys.exit('the first file is not the older build')
    print(f'older code {len(a):#x}, newer code {len(b):#x}', flush=True)

    print('== forecast')
    m = moved(a, b, FORECAST, 0, 256)
    print(f'{FORECAST:x} ->', ' '.join(f'{x:x}:{c}' for x, c in m) or 'not found')
    print('  old', a[FORECAST - 16:FORECAST + 64].hex())
    for x, _ in m[:2]:
        print(f'  new {x:x}', b[x - 16:x + 64].hex())
    calls = [x.start() for x in re.finditer(rb'(?=[\xe8\xe9](....))', a, re.S)
             if x.start() + 5 + struct.unpack('<i', x[1])[0] == FORECAST]
    v = collections.Counter()
    for p in calls[:20]:
        q = locate(a, b, p + 1)
        if q:
            v[q + 4 + struct.unpack_from('<i', b, q)[0]] += 1
    print(f'  callers {len(calls)} ->', ' '.join(f'{x:x}:{c}' for x, c in v.most_common(3)) or 'none matched', flush=True)

    # one pass over the older code: references to the globals, and to everything near the clock
    want = {t: g for g, (ts, _, _) in GROUPS.items() for t in ts}
    refs, around = collections.defaultdict(list), collections.defaultdict(list)
    for x in re.finditer(rb'(?=[\x05\x0d\x15\x1d\x25\x2d\x35\x3d](...[\x02-\x0e]))', a, re.S):
        t = x.start() + 5 + struct.unpack('<i', x[1])[0]
        for tail in (0, 1, 2, 4):
            if t + tail in want:
                refs[want[t + tail]].append(x.start() + 1)
        if CLOCK - 0x1000 <= t < CLOCK + 0x1000 and a[x.start() - 1] in b'\x8b\x8d\x89' \
                and a[x.start() - 2] & 0xf8 == 0x48:
            around[t].append(x.start() + 1)

    print('== offsets in the objects (older -> newer:places)')
    nums = sorted({o for _, os_, _ in GROUPS.values() for o in os_})
    pos = {o: [] for o in nums}
    for o, p in ((o, x.start()) for o in nums for x in re.finditer(re.escape(struct.pack('<I', o)), a)):
        if p > 2 and (0x80 <= a[p - 1] <= 0xbf and a[p - 1] & 7 != 4 or 0x80 <= a[p - 2] <= 0xbf and a[p - 2] & 7 == 4
                      or a[p - 2] == 0x69):
            pos[o].append(p)
    for g, (_, offs, least) in GROUPS.items():
        rs = sorted(refs[g])
        print(f'{g} (references {len(rs)})')
        for o in offs:
            ps = [p for p in pos[o] if near(rs, p, NEAR)
                  or sum(near(pos[k], p, NEAR) for k in offs if k != o) >= least]
            v, ev, lost = collections.Counter(), {}, 0
            for p in ps[::max(1, len(ps) // 30)][:30]:
                q = locate(a, b, p)
                if q is None:
                    lost += 1
                    continue
                n = struct.unpack_from('<I', b, q)[0]
                v[n] += 1
                ev.setdefault(n, (p, q))
            print(f'  {o:x} places {len(ps)} ->', ' '.join(f'{n:x}:{c}' for n, c in v.most_common(4)) or 'none matched',
                  f'(lost {lost})', flush=True)
            for n, (p, q) in ev.items():
                if n != o:
                    print(f'    old {p:x}', a[p - 24:p + 16].hex(), f'new {q:x}', b[q - 24:q + 16].hex())

    print('== clock')
    below = sorted((t for t in around if t <= CLOCK), reverse=True)
    above = sorted(t for t in around if t > CLOCK)
    out = []
    for side in (below, above):
        n = 0
        for t in side:
            v = collections.Counter()
            for p in around[t][:8]:
                q = locate(a, b, p)
                if q:
                    v[q + 4 + struct.unpack_from('<i', b, q)[0]] += 1
            if v:
                w, c = v.most_common(1)[0]
                out.append((t, w, c, len(around[t])))
                n += 1
                if n == 8:
                    break
    for t, w, c, k in sorted(out):
        print(f'  {t:x} (clock{t - CLOCK:+#x}) refs {k} -> {w:x}:{c}  gives clock {CLOCK + w - t:x}'
              + (' = ours' if CLOCK + w - t == CLOCK3 else ''))
    shown = 0
    for t in below[:12]:        # code that reaches the clock through the start of its block
        d = CLOCK - t
        k = bytes([d]) if d < 0x80 else struct.pack('<I', d)
        for p in around[t]:
            i = a.find(k, p + 4, p + 0x90)
            if d and i >= 0 and shown < 4:
                q = locate(a, b, p)
                print(f'  via {t:x}+{d:x} old {p:x}', a[p - 3:p + 0x90].hex())
                if q:
                    print(f'      new {q:x}', b[q - 3:q + 0x90].hex())
                shown += 1
                break
    print('== done')


if __name__ == '__main__':
    main()
