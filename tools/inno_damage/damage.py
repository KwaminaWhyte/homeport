#!/usr/bin/env python3
"""damage.py <innoextract built with checks> <runs> <installer>...: the runs behind run.sh.

Each run has a number, and the number decides the installer and the damage, so that a fault can be made again. The program is shut in
as Homeport does it (app/confined.py). Ends with 1 when there was a fault, and with 2 when it cannot open the undamaged installers.
"""
import collections
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import zlib

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../app'))
import confined

BYTES = 'some bytes anywhere'
NEAR = 'some bytes near the headers'
CUT = 'cut short'
HEADERS = 'the headers after their checksums'
GALAXY = 'made-up entries of GOG Galaxy'
PIECES = 'the data in pieces of its own, with odd sizes and marks'
KINDS = [BYTES, NEAR, CUT, HEADERS, HEADERS, GALAXY, GALAXY, PIECES]
MARKS = re.compile(rb'rDlPtS|Inno Setup Setup Data|zlb\x1a|idska32')     # where headers and pieces of data begin
OFFSETS = re.compile(rb'rDlPtS\xcd\xe6\xd7\x7b\x0b\x2a\x01')            # the table of a loader of Inno Setup 5.1.5 to 6.4
JOBS, LONGEST = 3, 600         # seconds; odd headers can make it unpack one block again for each file: 49 instead of 4, and 131 on a busy Mac
CHECKS = 'symbolize=0:detect_leaks=0:abort_on_error=0:hard_rss_limit_mb=2000:max_allocation_size_mb=1500'


def tool(program):
    found = confined.Tool(program)
    said = subprocess.run(['otool', '-l', program], capture_output=True, text=True, check=True).stdout
    paths = [re.search(r'path (\S+)', part)[1] for part in said.split('LC_RPATH')[1:]]
    found.reads += [os.path.realpath(p) for p in paths if os.path.isdir(p)] + ['/opt/homebrew/Cellar', '/opt/homebrew/opt']
    return found


def run(program, options, package, out, work, **more):
    """The exit code (None when it hangs), and all it said, with the reports of the checks."""
    env = {'TMPDIR': work, 'HOME': work, 'PATH': '/usr/bin:/bin', 'ASAN_OPTIONS': f'{CHECKS}:log_path={work}/report',
           'UBSAN_OPTIONS': f'print_stacktrace=1:symbolize=0:log_path={work}/report', **more}
    p = subprocess.Popen(confined.command(program, options + [package], package, out, work), stdin=subprocess.DEVNULL,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, cwd=work)
    try:
        said, code = p.communicate(timeout=LONGEST)[0], p.returncode
    except subprocess.TimeoutExpired:
        p.kill()
        said, code = p.communicate()[0], None
    said = said.decode('utf-8', 'replace')
    for name in os.listdir(work):
        if name.startswith('report'):
            with open(os.path.join(work, name), errors='replace') as f:
                said += '\n' + f.read()
            os.remove(os.path.join(work, name))
    return code, said


def in_pieces(data, r, work):
    """The installer without its data, which goes beside it as setup-1.bin and setup-2.bin. None for a loader of another version."""
    data = bytearray(data)
    for m in OFFSETS.finditer(data):
        at = m.start()
        if zlib.crc32(data[at:at + 40]) != struct.unpack_from('<I', data, at + 40)[0]:
            continue
        rest = bytes(data[struct.unpack_from('<I', data, at + 36)[0]:])
        struct.pack_into('<I', data, at + 36, 0)
        struct.pack_into('<I', data, at + 40, zlib.crc32(data[at:at + 40]))
        for name in ('setup-1.bin', 'setup-2.bin'):
            mark = r.choice((b'idska16\x1a', b'idska32\x1a', b'idskb32\x1a', b'idskb32\x1a', b'idskc32\x1a', bytes(r.randrange(256) for _ in range(8))))
            wide, body = mark[4:5] == b'b', rest[:r.randrange(1, 1 << 20)]
            size = len(body) + (16 if wide else 12)
            size = r.choice((size, size, size, 0, 1 << 31, (1 << 32) - 1, r.randrange(1 << 32)))
            sizes = struct.pack('<Q', r.choice((size, size, size | 1 << 63, 1 << 62))) if wide else struct.pack('<I', size)
            with open(os.path.join(work, name), 'wb') as f:
                f.write(mark + sizes + body)
        return data
    return None


def damaged(data, spots, kind, r):
    data = bytearray(data)
    if kind == CUT:
        return data[:r.choice((r.randrange(len(data)), r.choice(spots) + r.randrange(4000)))]
    for _ in range(r.choice((1, 3, 20))):
        at = r.randrange(len(data)) if kind == BYTES else min(len(data) - 1, r.choice(spots) + r.randrange(300))
        data[at] = r.choice((0, 255, 1, 127, 128, r.randrange(256)))
    return data


def one(program, number, installers, work):
    """(kind, exit code, what it said) of one run."""
    r = random.Random(number)
    name, data, spots = r.choice(installers)
    kind, more = r.choice(KINDS), {}
    if kind == PIECES:
        changed = in_pieces(data, r, work)
        if changed is None:
            kind = NEAR
    if kind in (HEADERS, GALAXY):
        changed, more = data, {'INNO_DAMAGE' if kind == HEADERS else 'INNO_GALAXY': str(number)}
    elif kind != PIECES:
        changed = damaged(data, spots, kind, r)
    package, out = os.path.join(work, 'setup.exe'), os.path.join(work, 'out')
    with open(package, 'wb') as f:
        f.write(changed)
    os.makedirs(out)
    whole = kind == PIECES or r.random() < .5
    code, said = run(program, ['--silent', '--exclude-temp'] + (['-d', out] if whole else ['--list', '--list-sizes']), package, out, work, **more)
    return name, kind, code, said


def main(path, runs, *paths):
    program, installers = tool(os.path.realpath(path)), []
    for p in paths:
        with open(p, 'rb') as f:
            data = f.read()
        installers.append((os.path.basename(p), data, [0, 0x30] + [m.start() for m in MARKS.finditer(data)]))
    with tempfile.TemporaryDirectory() as base:
        base = os.path.realpath(base)
        for p in paths:
            work = tempfile.mkdtemp(dir=base)
            os.makedirs(work + '/out')
            code, said = run(program, ['--silent', '--exclude-temp', '-d', work + '/out'], os.path.realpath(p), work + '/out', work)
            files = sum(len(names) for _, _, names in os.walk(work + '/out'))
            print(f'undamaged {os.path.basename(p)}: {files} files')
            shutil.rmtree(work)
            if code or not files:
                print(said[-2000:], file=sys.stderr)
                return 2
        left, lock, count, faults = iter(range(1, int(runs) + 1)), threading.Lock(), collections.Counter(), {}

        def work_through():
            while True:
                with lock:
                    number = next(left, None)
                if number is None:
                    return
                work = tempfile.mkdtemp(dir=base)
                name, kind, code, said = one(program, number, installers, work)
                shutil.rmtree(work)
                bad = code is None or not 0 <= code <= 2 or 'Sanitizer' in said or 'runtime error' in said
                with lock:
                    count[kind, 'a fault' if bad else 'opened' if code == 0 else 'refused'] += 1
                    if bad:
                        what = re.search(r'SUMMARY.*|runtime error.*', said)
                        places = re.findall(r'innoextract(?::arm64)?\+0x([0-9a-f]+)', said)[:6]
                        what = 'it hangs' if code is None else what[0] if what else f'ended with {code}'
                        faults.setdefault((what, tuple(places[:3])), []).append((number, name, kind, places, said))
        threads = [threading.Thread(target=work_through) for _ in range(JOBS)]
        for t in threads:
            t.start()
        for t in threads:
            t.join()
    for (kind, how), times in sorted(count.items()):
        print(f'{times:6} {how:8} {kind}')
    print(f'{sum(count.values())} runs, {sum(len(f) for f in faults.values())} with a fault')
    for (what, _), found in faults.items():
        number, name, kind, places, said = found[0]
        print(f'-- {len(found)} times, first in run {number} ({name}, {kind}): {what}')
        if places:
            where = ['atos', '-o', path, '-arch', 'arm64', '-l', '0x100000000'] + ['0x' + p for p in places]
            print(subprocess.run(where, capture_output=True, text=True).stdout)
        else:
            print(said[-300:].strip())
    return 1 if faults else 0


if __name__ == '__main__':
    sys.exit(main(*sys.argv[1:]))
