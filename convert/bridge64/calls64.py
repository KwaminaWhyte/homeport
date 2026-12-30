#!/usr/bin/env python3
"""calls64.py [--check] <build folder>: writes calls64.inc and calls64_d3d9.inc, the Windows calls that a 64-bit program can make straight to the kit.

For whoever changes the kit: run it when the kit has new calls, and check the list in. It takes every function that the kit
in the build folder defines, and keeps those for which the compiler can make a wrapper from the declaration (see bridge64.h).
Calls that the other *64* files answer themselves are left out, and so are those with a variable number of arguments.
With --check nothing is written, and it fails when the lists no longer fit the kit (the test calls64_list)."""
import glob, os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, f'{HERE}/..')
KIT = f'{HERE}/../../kit/src/platform/posix/include'
FLAGS = ['-std=gnu++17', '-arch', 'arm64', '-w', '-fshort-wchar', '-fno-builtin-wcslen', '-fms-extensions', '-DNOMINMAX', *(f'-I{HERE}/../{folder}' for folder in ('runtime', 'runtime64', 'bridge', 'bridge64', 'shaders', 'shared')), '-isystem', KIT, '-isystem', f'{KIT}_darwin',
         '-include', f'{HERE}/../../kit/src/window/game_names.h', '-include', f'{KIT}/rr95_posix_prelude.h', '-fsigned-char', '-ferror-limit=0', '-fno-caret-diagnostics']


def sdl(build):
    """The folders of SDL's headers, which the build has looked up."""
    with open(f'{build}/CMakeCache.txt') as f: found = re.search(r'^KIT_SDL_HEADERS:INTERNAL=(.+)$', f.read(), re.M)
    return [f'-isystem{folder}' for folder in found[1].split(';')] if found else []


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
    check, *folders = sys.argv[1:] if '--check' in sys.argv[1:2] else (None, *sys.argv[1:])
    if len(folders) != 1: sys.exit(__doc__)
    outs = {'calls64.inc': 'bridge64_calls.h', 'calls64_d3d9.inc': 'bridge64_d3d9.h'}
    from convert64 import bridge_names
    kit = defined(folders[0])
    if not kit: sys.exit(f'no built kit in {folders[0]}')  # or the lists would be emptied
    FLAGS.extend(sdl(folders[0]))
    left, stale = kit - bridge_names(without=outs), False
    for out, header in outs.items():
        names = compiles(left, header)
        left -= set(names)
        lines, line = [], '   '
        for item in (f' CALL64({n}),' for n in names):
            if len(line) + len(item) > 160: lines, line = [*lines, line], '   '
            line += item
        text = '// Written by calls64.py.\n' + '\n'.join([*lines, line]) + '\n'
        with open(f'{HERE}/{out}') as f: before = f.read()
        if check:
            differ = sorted(set(names) ^ set(re.findall(r'CALL64\((\w+)\)', before)))
            if differ: stale = True; print(f'{out} no longer fits the kit: {", ".join(differ)}')
        elif text != before:
            with open(f'{HERE}/{out}', 'w') as f: f.write(text)
        print(f'{out}: {len(names)} calls')
    if stale: sys.exit('Run convert/bridge64/calls64.py <build folder> and check the lists in.')


if __name__ == '__main__': main()
