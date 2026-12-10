#!/usr/bin/env python3
"""Build the code-cave patches in src/PPSA38500.xml from asm/*.s.

Each patch below is assembled with GNU as/ld at its cave address, and its
<PatchList> in the XML is rewritten to two lines: the cave and a
`jmp cave` hook (padded with nops) at the hook address. Other patches in the
XML (Weather fix, Mandy, ...) are copied from upstream and left as they are.

    python3 tools/build.py          # rebuild the XML in place
    python3 tools/build.py --check  # fail if the committed XML is out of date

Addresses are eboot.bin virtual addresses as PS Patch System uses them
(VI-Patch / HEN cheat offsets + 0x400000).
"""
import os, re, struct, subprocess, sys, tempfile
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
XML = os.path.join(ROOT, 'src', 'PPSA38500.xml')

# The free code area: the page padding after eboot.bin's .text segment
# (VI-Patch caves.map: 0x8F692DC..0x8F6C000, +0x400000).
CAVE_AREA = (0x093692DC, 0x0936C000)

PATCHES = [
    dict(name='Remove Regional Censorship', src='censorship.s', cave=0x0936B650,
         hook=0x0887B8A4, hook_len=8, syms=dict(RET=0x0887B8AC)),
    dict(name='Autosave Every 5 Minutes', src='autosave.s', cave=0x0936A940,
         hook=0x06974F70, hook_len=6,
         syms=dict(G_STATE=0x0C442F20, G_TIME=0x0EB99610, B1=0x0C443071, B2=0x0C742D72,
                   D1=0x0C45D778, D2=0x0C759740, P=0x0EB6F510, F_SLOT=0x06975940,
                   F_SAVE=0x06974EF0, RESUME=0x06974F76)),
    dict(name='Max Strength', src='statcheat.s', defs=['STRENGTH'], cave=0x0936B480,
         hook=0x023FB087, hook_len=7, syms=dict(SETSTAT=0x01E4AA80, RET=0x023FB08E)),
    dict(name='Max Focus', src='statcheat.s', defs=['FOCUS'], cave=0x0936B570,
         hook=0x023FB09E, hook_len=7, syms=dict(SETSTAT=0x01E4AA80, RET=0x023FB0A5)),
]

# Patches that may share bytes because they cannot be used together.
EXCLUSIVE = [{'Weather fix', 'Weather fix Classic'}]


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
            code = assemble(p, tmp)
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
