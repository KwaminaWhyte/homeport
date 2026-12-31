#!/usr/bin/env python3
"""same_code.py [revision] [program.exe ...]: does the converter still write the same C?

Converts each free game (every kit_convert_game in games/, when its .exe was fetched) with the converter as it is now and
as it was at a git revision (HEAD unless given), and says for each game whether the code is the same. When it is not, it
says how many functions differ and shows the first lines that do. Ends with 1 if anything differs.
Run it with the Python that has capstone and pefile."""
import argparse, difflib, glob, io, os, re, subprocess, sys, tarfile, tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
REGISTERS = re.compile(r'^((?:#(?:undef|define) .*\n)+)(void sub_[0-9a-f]+\(Cpu \*c\)\n)', re.M)  # which ones a function has: they belong to it
FUNCTION = re.compile(r'^(?=void sub_[0-9a-f]+\(Cpu \*c\)\n)', re.M)


def games():
    for path in sorted(glob.glob(f'{ROOT}/games/*/CMakeLists.txt')):
        with open(path) as f:
            for name, exe, rest in re.findall(r'^\s*kit_convert_game\((\S+)\s+"?([^\s")]+)"?([^)]*)\)', f.read(), re.M):
                starts = re.search(r'\bSTART((?:\s+0x[0-9a-fA-F]+)+)', rest)
                yield name, os.path.join(os.path.dirname(path), exe), [a for s in (starts[1].split() if starts else []) for a in ('--start', s)]


def convert(converter, exe, options, out):
    run = subprocess.run([sys.executable, '-B', f'{converter}/convert.py', exe, out, *options], capture_output=True, text=True)
    if run.returncode: return None, run.stderr.strip()[-500:] or f'ended with {run.returncode}'
    parts = {}
    for path in sorted(glob.glob(f'{out}/*.[ch]')):
        with open(path) as f: text = f.read()
        text = REGISTERS.sub(r'\2\1', text)
        for part in FUNCTION.split(text):
            function, file = re.match(r'void (sub_\w+)', part), os.path.basename(path)
            parts[function[1] if function else 'top of a file' if file.startswith('code_') else file] = part  # functions may move between files
    return parts, run.stdout.strip()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('revision', nargs='?', default='HEAD')
    ap.add_argument('programs', nargs='*')
    a = ap.parse_args()
    chosen = [(os.path.basename(p), p, []) for p in a.programs] or [g for g in games() if os.path.exists(g[1])]
    # the lists of the calls that there are read a file of the kit, which older revisions do not have
    names = subprocess.run(['git', '-C', ROOT, 'ls-tree', '--name-only', a.revision, 'kit/src/opengl/gl_names.inc'], capture_output=True, text=True).stdout.split()
    archive = subprocess.run(['git', '-C', ROOT, 'archive', a.revision, 'convert', *names], capture_output=True)
    if archive.returncode: sys.exit(archive.stderr.decode())
    differ = 0
    with tempfile.TemporaryDirectory() as folder, ThreadPoolExecutor(2) as pool:
        tarfile.open(fileobj=io.BytesIO(archive.stdout)).extractall(folder)
        jobs = [[pool.submit(convert, converter, exe, options, f'{folder}/{i}-{side}') for side, converter in (('old', f'{folder}/convert'), ('new', f'{ROOT}/convert'))]
                for i, (_, exe, options) in enumerate(chosen)]
        for (name, _, _), (old, new) in zip(chosen, jobs):
            (old, said_before), (new, said) = old.result(), new.result()
            if old is None or new is None:
                differ += 1
                print(f'{name}: not converted {"now: " + said if new is None else "then: " + said_before}')
                continue
            changed = [n for n in {**old, **new} if old.get(n) != new.get(n)]
            differ += bool(changed)
            count = sum(n.startswith('sub_') for n in new)
            print(f'{name}: ' + (f'{len(changed)} of {count} functions differ' if changed else f'the same, {count} functions'))
            if said != said_before: print(f'  then: {said_before}\n  now:  {said}')
            for n in changed[:3]:
                lines = [l for l in difflib.unified_diff(old.get(n, '').split('\n'), new.get(n, '').split('\n'), lineterm='', n=0) if not l.startswith(('---', '+++', '@@'))]
                print(f'  {n}:\n' + '\n'.join('    ' + l[:200] for l in lines[:6]))
        before = [p for p in (f'{folder}/convert/runtime/guest.h', f'{folder}/convert/guest.h') if os.path.exists(p)]  # it lay at the top until December 2026
        with open(before[0]) as f, open(f'{ROOT}/convert/runtime/guest.h') as g:
            if f.read() != g.read(): print('guest.h differs, so the same code may not mean the same program')
    return bool(differ)


if __name__ == '__main__':
    sys.exit(main())
