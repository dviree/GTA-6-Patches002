#!/usr/bin/env python3
"""Build the code-cave patches in src/PPSA38500.xml from asm/*.s.

Each patch below is either assembled from asm/*.s with GNU as/ld at its cave
address, or (blob=...) taken as finished machine code from blobs/*.json and
relocated to its cave: rel32 branches/calls and rip-relative operands are
re-encoded, and the build checks that every target outside the cave is
unchanged. The patch's <PatchList> in the XML is rewritten to two lines: the
cave and a `jmp cave` hook (padded with nops) at the hook address. Other
patches in the XML (Weather fix, Mandy, ...) are copied from upstream and
left as they are.

    python3 tools/build.py          # rebuild the XML in place
    python3 tools/build.py --check  # fail if the committed XML is out of date

Addresses are eboot.bin virtual addresses as PS Patch System uses them
(VI-Patch / HEN cheat offsets + 0x400000).
"""
import json, os, re, struct, subprocess, sys, tempfile
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
XML = os.path.join(ROOT, 'src', 'PPSA38500.xml')

# The free code area: the page padding after eboot.bin's .text segment
# (VI-Patch caves.map: 0x8F692DC..0x8F6C000, +0x400000).
CAVE_AREA = (0x093692DC, 0x0936C000)
# Used at runtime by the ELF payload (payload/main.c): ViceTuner's 120 Hz wrapper.
RESERVED = [(0x09369500, 0x0936956F, 'ELF 120 Hz cave')]

PATCHES = [
    dict(name='Remove Regional Censorship', src='censorship.s', cave=0x0936AAF0,
         hook=0x0887B8A4, hook_len=8, syms=dict(RET=0x0887B8AC)),
    dict(name='Autosave Every 5 Minutes', src='autosave.s', cave=0x0936A800,
         hook=0x06974F70, hook_len=6,
         syms=dict(G_STATE=0x0C442F20, G_TIME=0x0EB99610, B1=0x0C443071, B2=0x0C742D72,
                   D1=0x0C45D778, D2=0x0C759740, P=0x0EB6F510, F_SLOT=0x06975940,
                   F_SAVE=0x06974EF0, RESUME=0x06974F76)),
    dict(name='Max Strength', src='statcheat.s', defs=['STRENGTH'], cave=0x0936AE80,
         hook=0x023FB087, hook_len=7, syms=dict(SETSTAT=0x01E4AA80, CHARTAB=0x0B543D30, RET=0x023FB08E)),
    dict(name='Max Cardio', src='statcheat.s', defs=['CARDIO'], cave=0x0936AF60,
         hook=0x023FB08E, hook_len=7, syms=dict(SETSTAT=0x01E4AA80, CHARTAB=0x0B543D30, RET=0x023FB095)),
    dict(name='Smooth steering', src='smooth_steer.s', cave=0x09369380, hook=0x08812D39, hook_len=5,
         syms=dict(PAD0=0x0E463630, STATE=0x0EBC5F00, PED=0x0E0DBCB0, POOL=0x0E0ECE4C, RET=0x08812D3E)),
    dict(name='Max Focus', src='statcheat.s', defs=['FOCUS'], cave=0x0936B630,
         hook=0x023FB09E, hook_len=7, syms=dict(SETSTAT=0x01E4AA80, CHARTAB=0x0B543D30, RET=0x023FB0A5)),
    dict(name='Max Relationship', blob='max-relationship.json', cave=0x0936AD20,
         hook=0x04895F8B, hook_len=5),
    dict(name='Max Criminal Profile', blob='max-criminal-profile.json', cave=0x0936A940,
         hook=0x04895F90, hook_len=6),
    dict(name='First person', blob='first-person.json', cave=0x093692E0,
         hook=0x04FBE045, hook_len=19),
]

# Patches that may share bytes because they cannot be used together.
EXCLUSIVE = [{'Weather fix', 'Weather fix Classic'},
             {'Weather fix Classic', 'Full weather fix (181 days)'},
             {'Sky and side-lighting fix', 'No Dark Edges'}]


def run(*cmd):
    subprocess.run(cmd, check=True)


def assemble(p, tmp):
    base = os.path.join(tmp, re.sub(r'\W', '_', p['name']))
    run('as', '--64', *[f'--defsym={d}=1' for d in p.get('defs', [])],
        '-o', base + '.o', os.path.join(ROOT, 'asm', p['src']))
    run('ld', f'-Ttext={p["cave"]:#x}', '-e', '_start',
        *[f'--defsym={k}={v:#x}' for k, v in p['syms'].items()],
        '-o', base + '.elf', base + '.o')
    run('objcopy', '-O', 'binary', '-j', '.text', base + '.elf', base + '.bin')
    return open(base + '.bin', 'rb').read()


def external_refs(code, base):
    """Absolute targets of branches/calls leaving the code and of rip-relative operands."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    refs, n = [], 0
    for i in md.disasm(code, base):
        n += i.size
        m = re.search(r'rip ([+-]) (0x[0-9a-f]+)', i.op_str)
        if m:
            refs.append(('mem', i.address + i.size + int(m.group(1) + m.group(2), 16)))
        elif (i.mnemonic == 'call' or i.mnemonic.startswith('j')) and i.op_str.startswith('0x'):
            t = int(i.op_str, 16)
            if not base <= t < base + len(code):
                refs.append((i.mnemonic, t))
    if n != len(code):
        sys.exit(f'code at {base:#x} does not disassemble cleanly')
    return refs


def abs_to_rip(code, base):
    """Turn every 'mov r64, imm32' that holds an image address into the same-length
    'lea r64, [rip+disp32]', so the code does not depend on where the game is loaded."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    code = bytearray(code)
    n = 0
    for i in md.disasm(bytes(code), base):
        b = i.bytes
        if i.mnemonic == 'mov' and len(b) == 7 and b[0] in (0x48, 0x49) and b[1] == 0xC7 and 0xC0 <= b[2] <= 0xC7:
            imm = struct.unpack('<I', b[3:])[0]
            if not 0x401000 <= imm < 0x10000000:
                sys.exit(f'{i.address:#x}: unexpected immediate {imm:#x}')
            off = i.address - base
            code[off:off + 3] = bytes([0x48 | (4 if b[0] == 0x49 else 0), 0x8D, 0x05 | ((b[2] & 7) << 3)])
            struct.pack_into('<i', code, off + 3, imm - (i.address + 7))
            n += 1
    print(f'  converted {n} absolute addresses to rip-relative')
    return bytes(code)


def relocate(p):
    """Move finished machine code from its original cave to p['cave']."""
    import capstone
    blob = json.load(open(os.path.join(ROOT, 'blobs', p['blob'])))
    old, code = int(blob['original_cave'], 16), bytearray.fromhex(blob['code'])
    if p.get('abs2rip'):
        code = bytearray(abs_to_rip(code, old))
    orig = bytes(code)
    new, delta = p['cave'], p['cave'] - int(blob['original_cave'], 16)
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    md.detail = True
    for i in md.disasm(bytes(code), old):
        off = i.address - old
        is_rel_branch = (i.mnemonic == 'call' or i.mnemonic.startswith('j')) and i.op_str.startswith('0x')
        if is_rel_branch and i.imm_size == 4 and not old <= int(i.op_str, 16) < old + len(code):
            pos = off + i.imm_offset
        elif 'rip' in i.op_str and i.disp_size == 4:
            pos = off + i.disp_offset
        else:
            continue
        disp = struct.unpack_from('<i', code, pos)[0] - delta
        struct.pack_into('<i', code, pos, disp)
    code = bytes(code)
    if external_refs(code, new) != external_refs(orig, old):
        sys.exit(f'{p["name"]}: relocation changed a target')
    if int(blob['original_hook'], 16) != p['hook']:
        sys.exit(f'{p["name"]}: hook address differs from the blob')
    return code


def hook_bytes(p):
    rel = p['cave'] - (p['hook'] + 5)
    return b'\xe9' + struct.pack('<i', rel) + b'\x90' * (p['hook_len'] - 5)


def ranges(xml_text):
    out = []
    for m in re.finditer(r'<Metadata[^>]*Name="([^"]+)"[^>]*>(.*?)</Metadata>', xml_text, re.S):
        for a, v in re.findall(r'Address="(0x[0-9a-fA-F]+)"\s+Value="([0-9a-fA-F]+)"', m.group(2)):
            out.append((int(a, 16), int(a, 16) + len(v) // 2, m.group(1)))
    return out


def build():
    text = open(XML, encoding='utf-8').read()
    with tempfile.TemporaryDirectory() as tmp:
        for p in PATCHES:
            code = relocate(p) if 'blob' in p else assemble(p, tmp)
            end = p['cave'] + len(code)
            if not (CAVE_AREA[0] <= p['cave'] and end <= CAVE_AREA[1]):
                sys.exit(f'{p["name"]}: cave {p["cave"]:#x}-{end:#x} is outside the free area')
            lines = (f'\n      <Line Type="bytes" Address="0x{p["cave"]:08x}" Value="{code.hex()}" />'
                     f'\n      <Line Type="bytes" Address="0x{p["hook"]:08x}" Value="{hook_bytes(p).hex()}" />\n    ')
            pat = r'(<Metadata[^>]*Name="%s"[^>]*>\s*<PatchList>).*?(</PatchList>)' % re.escape(p['name'])
            text, n = re.subn(pat, lambda m: m.group(1) + lines + m.group(2), text, flags=re.S)
            if n != 1:
                sys.exit(f'{p["name"]}: entry not found in the XML')
            print(f'{p["name"]:28} cave {p["cave"]:#010x}-{end:#010x} ({len(code)} B)  hook {p["hook"]:#010x}')
    ET.fromstring(text.encode('utf-8'))
    r = ranges(text)
    for s, e, n in r:
        for s2, e2, n2 in RESERVED:
            if s < e2 and s2 < e:
                sys.exit(f'overlap: {n} {s:#x}-{e:#x} and {n2} {s2:#x}-{e2:#x}')
    for i, (s, e, n) in enumerate(r):
        for s2, e2, n2 in r[i + 1:]:
            if s < e2 and s2 < e and n != n2 and {n, n2} not in EXCLUSIVE:
                sys.exit(f'overlap: {n} {s:#x}-{e:#x} and {n2} {s2:#x}-{e2:#x}')
    return text


def main():
    text = build()
    old = open(XML, encoding='utf-8').read()
    if '--check' in sys.argv:
        if text != old:
            sys.exit('src/PPSA38500.xml is out of date: run python3 tools/build.py')
        print('src/PPSA38500.xml is up to date')
    elif text != old:
        open(XML, 'w', encoding='utf-8').write(text)
        print('wrote src/PPSA38500.xml')
    else:
        print('src/PPSA38500.xml unchanged')


if __name__ == '__main__':
    main()
