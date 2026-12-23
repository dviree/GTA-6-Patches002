#!/usr/bin/env python3
"""Find places of the older game build in the newer one. Only reads both files.

  python3 match_builds.py eboot-002.bin eboot-003.bin [NAME=older data RVA ...]

Both are decrypted eboot.bin files; the older one may also be only its code from RVA 0 (payload/dump.c).
Code: 8-byte pieces around the place are looked for in the newer code and vote for the distance moved. Data: every
instruction that reaches the address is followed to the newer build the same way, and its target there is a vote."""
import collections
import mmap
import re
import struct
import sys

CODE = {  # name: older RVA
    'control: weather story hook (want 14cb4ce)': 0x0151bf25,
    'control: censorship (want 83f26a4)': 0x0847b8a4,
    'stats hook (want 1fab7c7)': 0x01ffb087,
    'SETSTAT (want 19d09a0)': 0x01a4aa80,
}
SHOW = ('CHARTAB', 'G_STATE')   # print the code of the first references in both builds
DATA = {
    'control: weather block +34c (want d6b278c)': 0x0d796d4c,
    'control: frame lock (want e6d8228)': 0x0e7bbb08,
    'control: G_TIME (want e6b5d30)': 0x0e799610, 'control: P (want e68bc40)': 0x0e76f510,
    'CHARTAB': 0x0b143d30, 'G_STATE': 0x0c042f20, 'B1': 0x0c043071, 'CLOCK': 0x0dce66e0,
    'SN_COVER': 0x0d796f88, 'SN_A4': 0x0d42bcfc, 'SN_A8': 0x0d42c030, 'SN_AC': 0x0d42c034, 'SN_INT': 0x0d42c03c,
    'SN_B4': 0x0d42c040, 'SN_B8': 0x0d42c044, 'SN_PIDX': 0x0d42c048, 'SN_PCNT': 0x0d42bcbc, 'SN_PTBL': 0x0d42bcc0,
    'SN_PTBL2': 0x0d42b148, 'SN_MGR': 0x0d6663e8, 'SN_TEXSLOT': 0x0cd2a1b8, 'SN_TEXSRC': 0x0e53fcd0,
    'SN_GTPL': 0x0cd2a230, 'SN_GALT': 0x0cd2a1c0, 'SN_WOBJN': 0x0d796a04, 'SN_WOBJ': 0x0d796a18,
}


def text(path, raw_ok=False):
    f = open(path, 'rb')
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    o, parts = 0, None
    if m[:4] in (b'\x4f\x15\x3d\x1d', b'\x54\x14\xf5\xee'):
        n = struct.unpack_from('<H', m, 0x18)[0]
        o = 0x20 + n * 0x20
        parts = {}
        for i in range(n):
            p, off, sz, _ = struct.unpack_from('<4Q', m, 0x20 + i * 0x20)
            if p & 0x800:
                if p & 0xa:
                    sys.exit(f'{path}: part {i} is still encrypted or compressed (flags {p:#x})')
                parts[p >> 20 & 0xfff] = off
    if m[o:o + 4] != b'\x7fELF':
        if raw_ok and parts is None:
            return m[:], 0
        sys.exit(f'{path}: not a readable ELF')
    ph = struct.unpack_from('<Q', m, o + 0x20)[0]
    for i in range(struct.unpack_from('<H', m, o + 0x38)[0]):
        t, fl, off, va, _, sz, _, _ = struct.unpack_from('<2I6Q', m, o + ph + i * 56)
        if t == 1 and fl & 1:
            off = off if parts is None else parts[i]
            return m[off:off + sz], va
    sys.exit(f'{path}: no code part')


def moved(a, b, rva, before=96, after=160, span=0x600000, step=2):
    """[(new rva, votes)] best first"""
    v = collections.Counter()
    for p in range(max(0, rva - before), min(len(a) - 8, rva + after), step):
        k = a[p:p + 8]
        if len(set(k)) < 4:
            continue
        lo, hi, seen = max(0, p - span), min(len(b), p + span), []
        i = b.find(k, lo, hi)
        while i >= 0 and len(seen) < 5:
            seen.append(i)
            i = b.find(k, i + 1, hi)
        if len(seen) < 5:
            for i in seen:
                v[i - p] += 1
    return [(rva + d, n) for d, n in v.most_common(3)]


def main():
    global CODE, DATA, SHOW
    if sys.argv[3:]:    # only these, with two controls
        ask = {k: int(v, 16) for k, v in (x.split('=') for x in sys.argv[3:])}
        CODE, SHOW = {}, tuple(ask)
        DATA = {**{k: v for k, v in DATA.items() if 'G_TIME' in k or 'frame lock' in k}, **ask}
    a, va = text(sys.argv[1], True)
    b, vb = text(sys.argv[2])
    if va or vb:
        sys.exit(f'code starts at {va:#x} / {vb:#x}, expected 0')
    if a[0x04477f50:0x04477f55] != b'\xe9\x4b\xe8\xff\xff':
        sys.exit(f'the first file is not the older build (code {len(a):#x} bytes)')
    print(f'older code {len(a):#x}, newer code {len(b):#x}', flush=True)
    print('== code')
    for n, r in CODE.items():
        m = moved(a, b, r)
        print(n, f'{r:x} ->', ' '.join(f'{x:x}:{c}' for x, c in m) or 'not found')
    refs = collections.defaultdict(list)
    want = {}
    for n, r in DATA.items():
        for tail in (0, 1, 2, 4):
            want[r - tail] = (n, tail)      # disp's own target when tail bytes of immediate follow it
    pages = {w >> 12 for w in want}
    for x in re.finditer(rb'(?=[\x05\x0d\x15\x1d\x25\x2d\x35\x3d](....))', a, re.S):
        p = x.start() + 1
        t = p + 4 + struct.unpack('<i', x.group(1))[0]
        if t >> 12 in pages and t in want:
            refs[want[t]].append(p)
    print('== data')
    for n, r in DATA.items():
        ps = [(p, tail) for tail in (0, 1, 2, 4) for p in refs.get((n, tail), [])]
        total = len(ps)
        votes, pairs = collections.Counter(), []
        for span, most in ((0x600000, 10), (len(b), 3)):    # near first, then anywhere
            for p, tail in ps[::max(1, total // most)][:most]:
                m = moved(a, b, p, 48, 64, span, 4)
                if not m or m[0][1] < 3 or (len(m) > 1 and m[1][1] * 2 > m[0][1]):
                    continue
                q = m[0][0]
                if a[p - 2:p] == b[q - 2:q]:
                    votes[q + 4 + tail + struct.unpack_from('<i', b, q)[0]] += 1
                    pairs.append((p, q))
            if votes:
                break
        print(n, f'{r:x} refs {total} ->', ' '.join(f'{t:x}:{c}' for t, c in votes.most_common(4)) or 'not found', flush=True)
        if n in SHOW:
            for p, q in pairs[:3]:
                print(f'  old {p:x}', a[p - 40:p + 40].hex())
                print(f'  new {q:x}', b[q - 40:q + 40].hex(), flush=True)
            if not pairs:
                for p, tail in ps[:3]:
                    print(f'  old {p:x}', a[p - 40:p + 40].hex())
    print('== done')


if __name__ == '__main__':
    main()
