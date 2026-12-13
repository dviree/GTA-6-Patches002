#!/usr/bin/env python3
"""Export one of our generated patches as a C table for the CustomPatch fork.

Usage: tools/export_cp.py <name-in-PATCHES> <cave RVA, hex> <key> <orig hook bytes, hex>
The cave is placed at the given RVA (XML address = RVA + 0x400000).
"""
import importlib.util, os, sys, tempfile

spec = importlib.util.spec_from_file_location('build', os.path.join(os.path.dirname(__file__), 'build.py'))
b = importlib.util.module_from_spec(spec); spec.loader.exec_module(b)

name, cave_rva, key, orig_hex = sys.argv[1], int(sys.argv[2], 16), sys.argv[3], sys.argv[4]
p = dict(next(x for x in b.PATCHES if x['name'] == name))
orig = bytes.fromhex(orig_hex)
assert len(orig) == p['hook_len'], 'orig bytes must equal hook_len'
p['cave'] = cave_rva + 0x400000
code = b.assemble(p, tempfile.mkdtemp()) if 'src' in p else b.relocate(p)
hook_rva = p['hook'] - 0x400000
rel = p['cave'] - (p['hook'] + 5)
hook = bytes([0xE9]) + rel.to_bytes(4, 'little', signed=True) + b'\x90' * (p['hook_len'] - 5)

def arr(n, d):
    rows = [', '.join(f'0x{x:02x}' for x in d[i:i + 16]) for i in range(0, len(d), 16)]
    return f'static const uint8_t {n}[{len(d)}] = {{\n    ' + ',\n    '.join(rows) + '\n};\n'

print(f'/* {name}: cave RVA 0x{cave_rva:08x}..0x{cave_rva + len(code):08x}, hook RVA 0x{hook_rva:08x} */')
print(arr(f'{key}_0_patch', code), end='')
print(arr(f'{key}_1_orig', orig), end='')
print(arr(f'{key}_1_patch', hook), end='')
print(f'static const struct cp_patch_line {key}_lines[2] = {{\n'
      f'    {{ 0x{cave_rva:08x}u, {len(code)}u, NULL, {key}_0_patch, 1 }},\n'
      f'    {{ 0x{hook_rva:08x}u, {p["hook_len"]}u, {key}_1_orig, {key}_1_patch, 0 }}\n}};')
