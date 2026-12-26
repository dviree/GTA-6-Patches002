#!/usr/bin/env python3
"""Where the game keeps its own Focus statistic. Only reads both files; needs match_builds.py next to it.

  python3 find_focus.py eboot-002.bin eboot-003.bin

Finds two script functions of the older build (addresses: Caminos GTA VI Story Trainer) in the newer one, every place of
the newer code that names the statistic, and prints that code packed between two marks (tools/find_focus.py --unpack)."""
import base64
import re
import struct
import sys
import zlib

NATIVES = {'stat_set_int': 0x06cbc4d0, 'skill_set': 0x06cc1f60}     # older RVA
NAMES = {'focus': 0xe391e9e5, 'fitness_level': 0x29bf0dee}
SITES = {'meter_1': 0x05e07f69, 'meter_2': 0x05e081a9}            # older RVA: where Infinite Focus (Pouya CustomPatch 2.0.0) hooks
VTABLE = 0x0a368bb0                                               # older RVA: the class it checks for
CAP = 26000


def unpack(t):
    t = re.sub(r'\s+', '', t.split('=== KOD')[1].split('===')[1])
    d, o = zlib.decompress(base64.b64decode(t)), 0
    while o < len(d):
        rva, n = struct.unpack_from('<II', d, o)
        yield rva, d[o + 8:o + 8 + n]
        o += 8 + n


def body(b, rva, most=0x400):
    e = b.find(b'\xcc\xcc\xcc', rva, rva + most)
    return rva, b[rva:e if e > 0 else rva + most]


def around(b, at):
    s = b.rfind(b'\xcc\xcc\xcc', max(0, at - 0x500), at)
    return body(b, s + 3 if s > 0 else max(0, at - 0x180), 0x700)


def main():
    import collections
    from match_builds import moved, text
    a, _ = text(sys.argv[1], True)
    b, vb = text(sys.argv[2])
    if vb:
        sys.exit(f'code starts at {vb:#x}, expected 0')
    todo, got, size = [], {}, 0
    for n, r in NATIVES.items():
        m = moved(a, b, r)
        print(n, f'{r:x} ->', ' '.join(f'{x:x}:{c}' for x, c in m) or 'not found', flush=True)
        if m:
            todo.append((body(b, m[0][0]), 3))
    for n, r in SITES.items():
        m = moved(a, b, r)
        print(n, f'{r:x} ->', ' '.join(f'{x:x}:{c}' for x, c in m) or 'not found', a[r:r + 8].hex(), b[m[0][0]:m[0][0] + 8].hex() if m else '', flush=True)
        if m:
            todo.append((around(b, m[0][0]), 1))
    votes = collections.Counter()
    for x in re.finditer(rb'(?=\x48\x8d[\x05\x0d\x15\x1d\x35\x3d](....))', a, re.S):
        if x.start() + 7 + struct.unpack('<i', x.group(1))[0] == VTABLE:
            m = moved(a, b, x.start(), 48, 64)
            if m and b[m[0][0]:m[0][0] + 3] == a[x.start():x.start() + 3]:
                votes[m[0][0] + 7 + struct.unpack_from('<i', b, m[0][0] + 3)[0]] += 1
                if len(votes) == 1:
                    todo.append((around(b, m[0][0]), 0))
    print('meter_class', f'{VTABLE:x} ->', ' '.join(f'{x:x}:{c}' for x, c in votes.most_common(3)) or 'not found', flush=True)
    for n, v in NAMES.items():
        k, hits, i = struct.pack('<I', v), [], 0
        while (i := b.find(k, i)) >= 0:
            hits.append(i)
            i += 1
        print(n, len(hits), ' '.join(f'{x:x}' for x in hits[:24]), flush=True)
        todo += [(around(b, x), 1) for x in hits[:10]]
    while todo and size < CAP:
        (rva, c), deep = todo.pop(0)
        if rva in got or not c:
            continue
        got[rva] = c
        size += len(c)
        if not deep:
            continue
        for x in re.finditer(rb'(?=[\xe8\xe9](....))', c, re.S):
            t = rva + x.start() + 5 + struct.unpack('<i', x.group(1))[0]
            if 0 < t < len(b) and not t & 15 and t not in got:
                todo.append((body(b, t), deep - 1))
    z = base64.b64encode(zlib.compress(b''.join(struct.pack('<II', r, len(c)) + c for r, c in got.items()), 9)).decode()
    print(f'=== KOD {len(got)} functions, {size} bytes ===')
    for i in range(0, len(z), 150):
        print(z[i:i + 150])
    print('=== SLUT ===')


if __name__ == '__main__':
    if sys.argv[1:2] == ['--unpack']:
        for r_, c_ in unpack(sys.stdin.read()):
            print(f'{r_:x} {c_.hex()}')
    else:
        main()
