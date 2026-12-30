"""compare_runs.py first second player.py [milliseconds [setting]]: plays two builds of a game with the same random input on
the virtual clock and compares their pictures byte for byte. player.py's inputs(random, seed, length, setting) gives the
input as test options. Every run gets its own copy of the build, so saved games and settings do not mix.
The virtual clock also moves on after every 10,000 readings, so a change that only makes a game or the kit read it more or
less often can shift a picture by one step of a timer: look at the two pictures before you call that a fault."""
import hashlib, os, random, runpy, subprocess, sys, tempfile, time
from concurrent.futures import ThreadPoolExecutor

RUNS = 6


def play(program, folder, seed):
    os.makedirs(f'{folder}/home/Library/Application Support')
    subprocess.run(['cp', '-cR', os.path.dirname(os.path.abspath(program)), f'{folder}/game'], check=True)
    args, shots = [f'{folder}/game/{os.path.basename(program)}', '--clock', 'virtual', *inputs(random.Random(seed), seed, length, setting)], []
    for t in range(1000, length, max(1000, length // 200)):
        shots.append(f'{folder}/{t:07}.png')
        args += ['--shot', f'{t}:{shots[-1]}']
    began = time.time()
    run = subprocess.run(args + ['--quit', str(length)], capture_output=True, text=True, timeout=300,
                         env={**os.environ, 'HOME': f'{folder}/home', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy'})
    pictures = [hashlib.sha256(open(s, 'rb').read()).hexdigest() if os.path.exists(s) else 'none' for s in shots]
    return run.returncode, run.stderr.replace(folder, ''), pictures, shots, time.time() - began


first, second = sys.argv[1:3]
inputs = runpy.run_path(sys.argv[3])['inputs']
length = int(sys.argv[4]) if len(sys.argv) > 4 else 60000
setting = sys.argv[5] if len(sys.argv) > 5 else None
keep, failed = tempfile.mkdtemp(), 0
with ThreadPoolExecutor(6) as pool:
    runs = [[pool.submit(play, p, f'{keep}/{seed}-{i}', seed) for i, p in enumerate((first, second))] for seed in range(RUNS)]
for seed, pair in enumerate(runs):
    a, b = (run.result() for run in pair)
    different = [i for i, (x, y) in enumerate(zip(a[2], b[2])) if x != y or x == 'none']
    ok = not different and a[0] == b[0] and a[0] in (0, 1) and a[1] == b[1]  # some games end with 1
    failed += not ok
    print(f'run {seed}: {len(a[2]) - len(different)}/{len(a[2])} pictures the same ({len(set(a[2]))} distinct), exit {a[0]} {b[0]}, messages {"same" if a[1] == b[1] else "differ"}, {a[4]:.1f}s {b[4]:.1f}s')
    if different:
        print('  first difference:', a[3][different[0]], b[3][different[0]])
    if a[1] != b[1]:
        print('  first said:', a[1][-300:], '\n  second said:', b[1][-300:])
sys.exit(failed != 0)
