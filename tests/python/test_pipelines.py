#!/usr/bin/env python3
"""DXVK's list of pipelines from earlier runs: written at the first start, used at the second, and never in the way when it is damaged.

    test_pipelines.py <d3d9_tests>
"""
import os
import pathlib
import re
import subprocess
import sys
import tempfile

PIPELINES = 60 # of tests/graphics/d3d9/pipelines.cpp
HEADER = 24


def main():
    program, failed = sys.argv[1], 0
    with tempfile.TemporaryDirectory() as home:
        folder = pathlib.Path(home, 'Library/Application Support')
        folder.mkdir(parents=True)

        def run(what, wanted):
            nonlocal failed
            done = subprocess.run([program, 'pipelines'], capture_output=True, text=True, timeout=60,
                                  env={**os.environ, 'HOME': home, 'SDL_VIDEO_DRIVER': 'dummy', 'DXVK_LOG_LEVEL': 'info'})
            found = re.search(r'(\d+) pipelines from earlier runs', done.stdout + done.stderr)
            known = int(found[1]) if found else -1
            good = done.returncode == 0 and known == wanted
            failed += not good
            print('ok    ' if good else 'FAILED', f'{what}: {known} known, {wanted} wanted;', done.stdout.strip())
            if not good: print('\n'.join(line for line in done.stderr.splitlines() if not line.startswith('info')))

        run('the first start', 0)
        run('the second', PIPELINES)
        file, = folder.rglob('*.dxvk.pipelines')
        whole = file.read_bytes()
        entry = (len(whole) - HEADER) // PIPELINES
        file.write_bytes(whole[:HEADER + 40 * entry + entry // 2])
        run('cut off in the middle of one', 40)
        run('and whole again after that', PIPELINES)
        damaged = bytearray(whole)
        damaged[8] ^= 1 # the size of a state, as another build of the library would have it
        file.write_bytes(damaged)
        run('of another version', 0)
        run('which is then replaced', PIPELINES)
    return bool(failed)


if __name__ == '__main__':
    sys.exit(main())
