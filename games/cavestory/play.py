"""A random player for tests/python/compare_runs.py: starts a new game, clicks through the talking, then runs, jumps, shoots and looks at the menus."""


def inputs(r, seed, length, _):
    out = []
    for t in range(3000, 28000, 200):  # the title, then the story up to the first room
        out += ['--press', f'{t}:z']
    t = 30000
    while t < length:
        kind, wait = r.random(), r.randrange(200, 1800)
        if kind < .75:
            out += ['--hold', f'{t}:{r.choice(["Left", "Right", "Right", "Left", "Up", "Down"])},{wait}']
            for i in range(0, wait, 450):
                if r.random() < .6:
                    out += ['--hold', f'{t + i}:z,{r.randrange(60, 400)}']
        elif kind < .85:
            out += ['--hold', f'{t}:x,{wait}']
        elif kind < .92:
            out += ['--press', f'{t}:Down', '--press', f'{t + 700}:z', '--press', f'{t + 1400}:z', '--press', f'{t + 2100}:z']
            wait = 2500
        else:
            key = r.choice('qwas')
            out += ['--press', f'{t}:{key}', '--press', f'{t + 900}:{key}']
            wait = 1500
        t += wait + r.randrange(20, 300)
    return out
