"""A random adventurer for tests/python/compare_runs.py: picks a hero, then walks, clicks, opens help, saves and loads."""
HEROES = ['300,200', '680,200', '300,550', '680,550']


def inputs(r, seed, length, _):
    out = ['--click', '1000:200,690', '--click', f'3000:{HEROES[seed % 4]}', '--press', '6300:Return']
    t = 7000
    while t < length:
        kind, wait = r.random(), r.randrange(300, 2500)
        if kind < .6:
            out += ['--hold', f'{t}:{r.choice(["Left", "Right", "Up", "Down"])},{wait}']
        elif kind < .8:
            for i in range(0, wait, 300):
                out += ['--click', f'{t + i}:{r.randrange(100, 700)},{r.randrange(100, 590)}']
        elif kind < .87:
            out += ['--right-click', f'{t}:{r.randrange(100, 700)},{r.randrange(100, 590)}']
        elif kind < .9:
            out += ['--press', f'{t}:F1', '--press', f'{t + 1200}:Return']
            wait = 2500
        else:
            out += ['--press', f'{t}:{r.choice(["F3", "F3", "F4", "F2", "F11", "Space", "Return"])}']
        t += wait + r.randrange(50, 400)
    return out
