#!/usr/bin/env python3
"""Check a decrypted eboot.bin of the newer game update against our patch table, and look for the places that are not
mapped yet. Only reads the file. Usage: python3 check_eboot.py /path/to/eboot.bin"""
import hashlib
import mmap
import re
import struct
import sys

# patch, RVA, expected bytes (a number = a code cave of that many zero bytes)
LINES = [
    ('first_person', 0x08ec92e0, 156),
    ('first_person', 0x04a84d03, '80bbd8000000018b83980000000f84500d0000'),
    ('close_game_fix', 0x064885d2, '20'),
    ('skip_intro_logos', 0x0432c7a0, 'e94be8ffffcccccccccccccccccccccc'),
    ('skip_intro_logos', 0x0432c793, 'cccccccccccccccccc'),
    ('no_dark_edges', 0x063cd689, 'c5f810054f842e07'),
    ('no_dark_edges', 0x063cd6a4, 'c5fa100550842e07'),
    ('no_dark_edges', 0x063cd6b2, 'c5f8c60545842e074c'),
    ('no_dark_edges', 0x063cd76e, 'c5fa1005de832e07'),
    ('no_dark_edges', 0x063cd77c, 'c5f8c605d3832e074c'),
    ('no_motion_blur', 0x037cf7ef, 'e83ce0ffff'),
    ('no_motion_blur', 0x037cf932, 'e8f9deffff'),
    ('no_depth_of_field', 0x03f1b9db, '02'),
    ('no_lens_flare', 0x00973d9d, '2c5e924b'),
    ('no_lens_flare', 0x00973d83, '2c5e924b'),
    ('no_lens_flare', 0x0097323f, 'c4c17a1086f4010000'),
    ('no_lens_flare', 0x00973250, '0f87250b0000'),
    ('no_vignette', 0x009730ce, '84'),
    ('no_vignette', 0x009730f5, '84'),
    ('pssr_sky_flash_fix_ps5_pro', 0x061f5ae0, 'c745b801000000'),
    ('weather_fix_classic', 0x014b8b01, '488b74d608488d3cbf31d2440fb74cfe1041f7f1418957084c8b44fe08488b3dc39f1f0c418b0490488d34808d42ff'),
    ('weather_fix_classic', 0x014b8b7f, '418b0c90'),
    ('full_weather_fix_181_days', 0x014b8b01, '488b74d608488d3cbf31d2440fb74cfe1041f7f1418957084c8b44fe08488b3dc39f1f0c418b0490488d34808d42ff'),
    ('full_weather_fix_181_days', 0x014b8b7f, '418b0c90'),
    ('full_weather_fix_181_days', 0x0529beb0, '55415741564155415453'),
    ('autosave_every_5_minutes', 0x064892d0, '554889e55350'),
    ('max_strength', 0x01fab7c7, '4883ec104889f2'),
    ('max_cardio', 0x01fab7ce, '488b47088b7704'),
    ('max_focus', 0x01fab7de, '4889f1c5d057ed'),
    ('mandy_replaces_lucia', 0x08ec9700, 233),
    ('mandy_replaces_lucia', 0x08ec9b80, 1127),
    ('mandy_replaces_lucia', 0x08ecac00, 286),
    ('mandy_replaces_lucia', 0x01076cec, 'e8ff200000'),
    ('mandy_replaces_lucia', 0x06b98f7b, 'e8c08046f9'),
    ('no_clothing', 0x08ec9580, 378),
    ('no_clothing', 0x08ec9800, 893),
    ('no_clothing', 0x08eca000, 501),
    ('no_clothing', 0x08eca39e, 88),
    ('no_clothing', 0x08ecae00, 109),
    ('no_clothing', 0x05b2f35f, '4889df31f6'),
    ('no_clothing', 0x06b98edb, 'e8608146f9'),
    ('weather_fix', 0x08eca400, 506),
    ('weather_fix', 0x014cb4ce, '833d7b0ea60900'),
    ('sky_and_side_lighting_fix', 0x063cd689, 'c5f810054f842e07'),
    ('sky_and_side_lighting_fix', 0x063cd6a4, 'c5fa100550842e07'),
    ('sky_and_side_lighting_fix', 0x063cd6b2, 'c5f8c60545842e074c'),
    ('sky_and_side_lighting_fix', 0x063cd76e, 'c5fa1005de832e07'),
    ('sky_and_side_lighting_fix', 0x063cd77c, 'c5f8c605d3832e074c'),
    ('max_criminal_profile', 0x08ecab60, 30),
    ('max_criminal_profile', 0x08ecab80, 25),
    ('max_criminal_profile', 0x08ecaba0, 25),
    ('max_criminal_profile', 0x05d3353c, 'c5fa118b44010000'),
    ('max_criminal_profile', 0x06bc8b1a, 'c5fa104308c5fa118044010000'),
    ('max_criminal_profile', 0x064caa63, 'c5fa118044010000'),
    ('max_criminal_profile', 0x06bccb8a, '48638048010000'),
    ('smooth_steering', 0x0838a8f9, 'c578134338'),
    ('smooth_steering', 0x08ecae80, 305),
    ('max_relationship', 0x0434a7db, 'e8305443fd'),
    ('max_relationship', 0x08ecad20, 205),
    ('remove_regional_censorship', 0x083f26a4, '89f981c900100000'),
    ('remove_regional_censorship', 0x08ecaaf0, 19),
    ('fps', 0x03d1dd04, '8b831c0e0000'),
    ('fps', 0x03fc24f1, '418b8604020000'),
    ('fps', 0x03d1dd80, '8b8014060000'),
    ('fps', 0x0409e2a1, 'c5fa1105373da606'),
    ('res_pct', 0x061f98e0, 'c4e27918051b099e03c5f8138790000000c3'),
    ('res_pct', 0x061f56e5, '4181f870080000751a81f9'),
    ('120hz', 0x043581ad, 'b83c000000'),
    ('120hz', 0x043581c6, '83fe3d0f'),
    ('120hz', 0x084915cd, 'b83c000000'),
    ('120hz', 0x084915e6, '83fe3d0f'),
    ('120hz', 0x0849703b, 'b83c000000'),
    ('120hz', 0x08497055, '83fe3d44'),
    ('build', 0x0421af88, 'e853b5ca04e87e50defb4489f74c89fe'),
    ('build', 0x014ca532, '803de7b81e0d007516803d70a81a0d00'),
    ('build', 0x05d32e7a, '488b05affc54064885c00f84350a0000'),
]


def segments(m):
    """[(rva, file offset, size, executable)]"""
    o, blocks = 0, {}
    if m[:4] in (b'\x4f\x15\x3d\x1d', b'\x54\x14\xf5\xee'):      # SELF: segment table, then the ELF header
        n = struct.unpack_from('<H', m, 0x18)[0]
        o = 0x20 + n * 0x20
        for i in range(n):
            props, off, fsz, _ = struct.unpack_from('<4Q', m, 0x20 + i * 0x20)
            if props & 0x800:
                blocks[props >> 20 & 0xfff] = (off, fsz, props)
        print(f'SELF file, {n} parts')
    if m[o:o + 4] != b'\x7fELF':
        sys.exit(f'Not a readable ELF (starts with {m[:16].hex()}): probably still encrypted.')
    phoff = struct.unpack_from('<Q', m, o + 0x20)[0]
    size, count = struct.unpack_from('<2H', m, o + 0x36)
    out = []
    for i in range(count):
        t, fl, off, va, _, fsz, _, _ = struct.unpack_from('<2I6Q', m, o + phoff + i * size)
        if t not in (1, 0x61000010) or not fsz:
            continue
        if o:
            if i not in blocks:
                continue
            off, bsz, props = blocks[i]
            if props & 0xa:
                sys.exit(f'SELF part {i} is encrypted or compressed (flags {props:#x}).')
        out.append([va, off, fsz, fl & 1])
    if not out:
        sys.exit('No loadable parts found.')
    base = min(s[0] for s in out) & ~0xfff
    print(f'ELF ok, base {base:#x}:', ' '.join(f'{s[0] - base:#x}+{s[2]:#x}{"x" if s[3] else ""}' for s in out))
    return [(s[0] - base, *s[1:]) for s in out]


def main():
    f = open(sys.argv[1], 'rb')
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    print('size', len(m), 'sha256', hashlib.sha256(m).hexdigest())
    segs = segments(m)

    def rd(rva, n):
        for a, off, sz, _ in segs:
            if a <= rva and rva + n <= a + sz:
                return m[off + rva - a:off + rva - a + n]
        return None

    print('== our table')
    bad = ok = 0
    for k, a, w in LINES:
        n = w if isinstance(w, int) else len(w) // 2
        got = rd(a, n)
        if isinstance(w, int):
            if got is None:       # page padding after the code: not stored in the file, zero in memory
                good = True
            else:
                good = not got.strip(b'\0') or not got.strip(b'\xcc')
        else:
            good = got == bytes.fromhex(w)
        if good:
            ok += 1
        else:
            bad += 1
            print(f'DIFF {k} {a:#010x} want {"zeros" if isinstance(w, int) else w} got {got[:24].hex() if got else None}')
    print(f'{ok} ok, {bad} differ')

    ta, toff, tsz, _ = next(s for s in segs if s[3])
    text = m[toff:toff + tsz]

    def show(name, a, n):
        b = rd(a, n)
        print(f'{name} {a:#x} {b.hex() if b else None}')

    print('== stats')
    hits = [ta + x.start() for x in re.finditer(re.escape(bytes.fromhex('4883ec104889f2488b47088b7704')), text)]
    print('hook hits', len(hits))
    for h in hits[:3]:
        show('hook', h - 0x40, 0xc0)
    setters = {}
    for x in re.finditer(rb'(?:\x39|\x89|\x3b)\x77\x2c', text):
        p = x.start()
        s = text.rfind(b'\xcc\xcc', max(0, p - 0x80), p)
        s = s + 2 if s >= 0 else p & ~0xf
        setters.setdefault(ta + s, ta + p)
    near = sorted(setters)
    print('setter candidates', len(near))
    pre = [s for s in near if 0x01700000 <= s <= 0x01b00000]
    for s in pre[:12]:
        show('setter', s, 0x50)

    print('== autosave')
    lo, hi = 0x06470000 - ta, 0x064b0000 - ta
    cand = [ta + lo + x.start() for x in re.finditer(rb'\x55\x48\x89\xe5\x53\x50', text[lo:hi])]
    cand = [c for c in cand if rd(c - 0x80, 4) == b'\x55\x48\x89\xe5']
    print('hook candidates', len(cand))
    calls = {}
    want = {c - 0x80 for c in cand}
    for x in re.finditer(rb'(?=[\xe8\xe9](....))', text, re.S):
        t = ta + x.start() + 5 + struct.unpack('<i', x.group(1))[0]
        if t in want:
            calls.setdefault(t, []).append(ta + x.start())
    for c in cand[:8]:
        cs = calls.get(c - 0x80, [])
        show('save+hook', c - 0x80, 0x140)
        show(' slot?', c + 0x9d0 - 0x10, 0x30)
        for y in cs[:4]:
            show(' called', y - 0x40, 0x50)

    print('== data references (RVA:count)')
    spots = {'characters': 0x0b09f5e0, 'clock': 0x0dc02a30, 'criminal/save P': 0x0e68bc10}
    cnt = {}
    for x in re.finditer(rb'(?=[\x05\x0d\x15\x1d\x25\x2d\x35\x3d](....))', text, re.S):
        t = ta + x.start() + 5 + struct.unpack('<i', x.group(1))[0]
        if 0x0b09f500 <= t <= 0x0b09f6c0 or 0x0dc02980 <= t <= 0x0dc02ae0 or 0x0e68bb00 <= t <= 0x0e68bd00:
            cnt[t] = cnt.get(t, 0) + 1
    for n, a in spots.items():
        r = sorted((t, c) for t, c in cnt.items() if abs(t - a) <= 0xc0)
        print(n, hex(a), ' '.join(f'{t:x}:{c}' for t, c in r))
    print('== done')


if __name__ == '__main__':
    main()
