"""A random skier for tests/python/compare_runs.py. The setting is a window size to keep; without one some runs resize."""


def inputs(r, seed, length, size):
    out = ['--press', '200:Down']
    for t in range(500, length, 250):
        out += ['--press', f'{t}:{r.choice(["Down"] * 6 + ["Left", "Right", "Insert", "Up", "Keypad 1", "Keypad 3"])}']
    if size:
        out += ['--size', f'10:{size}']
    elif seed % 2:
        for t in range(5000, length, 9000):
            out += ['--size', f'{t}:{r.randrange(300, 1200)},{r.randrange(300, 900)}']
    if seed % 3 == 1:
        out += ['--press', '300:f']
    if seed % 3 == 2:
        for t in range(3000, length, 7000):
            out += ['--mouse', f'{t}:{r.randrange(50, 700)},{r.randrange(300, 700)}']
    return out
