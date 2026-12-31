#!/usr/bin/env python3
"""interfaces64.py <build folder>: writes interfaces64_*.inc, the methods of each COM interface the bridge for 64-bit programs knows.

For whoever changes the kit's headers: run it after a change of an interface, and check the lists in. The compiler's own reading
of the headers, SDL's as that build found them, gives each interface with the one it is made from; the identifiers come from the headers and bridge_com_ids.cpp."""
import glob, os, re, subprocess, sys
from calls64 import FLAGS, HERE, sdl

KIT = f'{HERE}/../../kit'
SETS = {'direct': 'bridge64_calls.h', 'd3d9': 'bridge64_d3d9.h', 'd3d11': 'bridge64_d3d11.h', 'd3d10': 'bridge64_d3d10.h', 'd3d12': 'bridge64_d3d12.h'}
OWN = {('IDirect3DSurface9', 'GetDC'): 'kit_surface_get_dc', ('IDirect3DSurface9', 'ReleaseDC'): 'kit_surface_release_dc',
       ('ID3DXAnimationController', 'AdvanceTime'): 'd3dx_frames64::advance_time'} # what the Direct3D 9 below cannot do
METHOD = re.compile(r'virtual\b[^;(]*?(\w+)\s*\(')


def identifiers():
    found = {}
    number = r'(?:0x)?[0-9a-fA-F]+[uUlL]*'
    paths = sorted(glob.glob(f'{KIT}/src/platform/posix/include/*.h') + glob.glob(f'{KIT}/include_d3d*/*.h')) + [f'{HERE}/{name}_methods64.h' for name in ('d3d11', 'd3d10', 'd3d12', 'dxgi')]
    for path in paths:
        text = open(path, encoding='utf-8', errors='replace').read()
        for name, numbers in re.findall(rf'(?:DEFINE_GUID|__CRT_UUID_DECL|KIT_DXGI_ID|DXGI_ID)\s*\(\s*(?:IID_)?(\w+)\s*,((?:\s*{number}\s*,?){{11}})\s*\)', text):
            found.setdefault(name, [int(n.rstrip('uUlL'), 16) for n in re.findall(number, numbers)])
    for numbers, name in re.findall(r'\{\{([^"]*?)\}\s*\}, "(\w+)"\}', open(f'{HERE}/../bridge/bridge_com_ids.cpp').read()):
        found.setdefault(name, [int(n, 16) for n in re.findall(r'0x[0-9a-fA-F]+', numbers)])
    return found


def interfaces(header):
    """name -> (base, methods in the order of the table), as the C++ compiler sees them."""
    flags = [f for f in FLAGS if f != '-w'] + ['-I', f'{KIT}/include_d3d9', '-I', f'{KIT}/src/d3d9']
    run = subprocess.run(['clang++', *flags, '-w', '-E', '-P', '-x', 'c++', '-'], input=f'#include "{header}"\n', capture_output=True, text=True, check=True)
    text, out = run.stdout, {}
    for m in re.finditer(r'\bstruct\s+(I[A-Z]\w+)\s*(?::\s*(?:public\s+)?(\w+)\s*)?\{', text):
        depth, end = 1, m.end()
        while depth: depth, end = depth + {'{': 1, '}': -1}.get(text[end], 0), end + 1
        body = text[m.end():end - 1]
        methods = METHOD.findall(body)
        if methods or m[2]: out[m[1]] = (m[2], methods)
    return out


def main():
    if len(sys.argv) != 2: sys.exit(__doc__)
    FLAGS.extend(sdl(sys.argv[1]))
    ids = identifiers()
    done = set()
    for kind, header in SETS.items():
        everything = interfaces(header)
        lines, known = [], []
        def whole(name):
            base, methods = everything[name]
            return (whole(base) if base in everything else []) + [(name, m) for m in methods]
        names = [n for n in everything if n not in done and n != 'IUnknown' and whole(n)[0] == ('IUnknown', 'QueryInterface')]
        done.update(names)
        lines += [f'template <> const Interface64 *interface64<{n}>();' for n in names]
        for name in names:
            rows = []
            for owner, method in whole(name):
                own = OWN.get((owner, method))
                rows.append(f'KIT64({owner}, {method}, {own})' if own else f'{"WIDE64" if method.startswith("Kit") else "METHOD64"}({owner}, {method})')
            iid = ids.get(name)
            if iid:
                a, b, c, *rest = iid
                known.append(name)
                lines.append(f'const GUID id64_{name} = {{0x{a:08x}, 0x{b:04x}, 0x{c:04x}, {{{", ".join(f"0x{n:02x}" for n in rest)}}}}};')
            lines.append(f'INTERFACE64({name}, {"&id64_" + name if iid else "nullptr"},')
            line = '   '
            for i, row in enumerate(rows):
                row = f' {row}' + (',' if i + 1 < len(rows) else ')')
                if len(line) + len(row) > 160: lines, line = [*lines, line], '   '
                line += row
            lines.append(line)
        lines.append(f'void know_interfaces64_{kind}()\n{{\n    static const Interface64 *const all[] = {{')
        lines += [f'        interface64<{n}>(),' for n in known]
        lines.append('    };\n    com_interfaces64(all, static_cast<int>(sizeof all / sizeof *all));\n}')
        with open(f'{HERE}/interfaces64_{kind}.inc', 'w') as f: f.write('// Written by interfaces64.py.\nnamespace {\n' + '\n'.join(lines) + '\n}\n')
        print(kind, len(names), 'interfaces;', 'no identifier:', ' '.join(n for n in names if n not in known) or 'none')


if __name__ == '__main__': main()
