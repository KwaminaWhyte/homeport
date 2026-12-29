#!/usr/bin/env python3
"""calls64.py <build folder>: writes calls64.inc and calls64_d3d9.inc, the Windows calls that a 64-bit program can make straight to the kit.

For whoever changes the kit: run it when the kit has new calls, and check the list in. It takes every function that the kit
in the build folder defines, and keeps those for which the compiler can make a wrapper from the declaration (see bridge64.h).
Calls that the other *64* files answer themselves are left out, and so are those with a variable number of arguments."""
import glob, os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
KIT = f'{HERE}/../kit/src/platform/posix/include'
FLAGS = ['-std=gnu++17', '-arch', 'arm64', '-w', '-fshort-wchar', '-fno-builtin-wcslen', '-fms-extensions', '-DNOMINMAX', '-I', HERE, '-isystem', KIT, '-isystem', f'{KIT}_darwin',
         '-include', f'{HERE}/../kit/src/window/game_names.h', '-include', f'{KIT}/rr95_posix_prelude.h', '-fsigned-char', '-ferror-limit=0', '-fno-caret-diagnostics']


def defined(build):
    names = set()
    for path in glob.glob(f'{build}/kit/CMakeFiles/kit_objects.dir/**/*.o', recursive=True):
        text = subprocess.run(['nm', '-gUj', path], capture_output=True, text=True, check=True).stdout
        names.update(n[1:] for n in text.split() if re.fullmatch(r'_[A-Za-z_]\w*', n) and not n.startswith(('__Z', '_kit_', '_rr95_')))
    return names


def compiles(names, header):
    """Those of the names that make a wrapper, by dropping the ones whose lines have errors."""
    names = sorted(names)
    while True:
        with tempfile.TemporaryDirectory() as folder:
            path = f'{folder}/try.cpp'
            head = f'#include "{header}"\n#define TRY(name) extern const Bridge64 try_##name; const Bridge64 try_##name = CALL64(name);\n#line 1 "names"\n'
            with open(path, 'w') as f: f.write(head + '\n'.join(f'TRY({n})' for n in names) + '\n')
            run = subprocess.run(['clang++', *FLAGS, '-fsyntax-only', path], capture_output=True, text=True)
        bad = {int(n) for n in re.findall(r'^names:(\d+):', run.stderr, re.M)}
        if not run.returncode: return names
        if not bad: sys.exit(run.stderr[:3000])
        for i in sorted(bad):
            why = re.search(rf'^names:{i}:.*?: error: (.*)', run.stderr, re.M)
            if why and 'undeclared' not in why[1]: print(f'left out: {names[i - 1]}: {why[1]}')
        names = [n for i, n in enumerate(names, 1) if i not in bad]


def main():
    if len(sys.argv) != 2: sys.exit(__doc__)
    outs = {'calls64.inc': 'bridge64_calls.h', 'calls64_d3d9.inc': 'bridge64_d3d9.h'}
    for name in outs: open(f'{HERE}/{name}', 'w').close()
    from convert64 import bridge_names
    left = defined(sys.argv[1]) - bridge_names()
    for out, header in outs.items():
        names = compiles(left, header)
        left -= set(names)
        lines, line = [], '   '
        for item in (f' CALL64({n}),' for n in names):
            if len(line) + len(item) > 160: lines, line = [*lines, line], '   '
            line += item
        with open(f'{HERE}/{out}', 'w') as f: f.write('// Written by calls64.py.\n' + '\n'.join([*lines, line]) + '\n')
        print(f'{out}: {len(names)} calls')


if __name__ == '__main__': main()
