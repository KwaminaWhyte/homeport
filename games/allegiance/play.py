"""A random flight in the practice arena for tests/python/compare_runs.py, from the first start on: it asks whether to train."""


def inputs(r, seed, length, setting):
    out = []
    for at, place in (6000, '292,357'), (8000, '322,357'), (10000, '87,290'), (12000, '738,215'), (14000, '400,300'):
        out += ['--mouse', f'{at}:{place}', '--hold', f'{at + 300}:Mouse:200']
    for t in range(17000, length, 500):
        out += ['--mouse', f'{t}:{r.randrange(250, 550)},{r.randrange(200, 400)}']
        key = r.choice(['\\', '=', '-', 'q', 'e', 'f', 'Mouse', 'Mouse', 'Mouse', 'F2', 'F3'])
        out += ['--hold', f'{t + 100}:{key}:{r.randrange(50, 380)}']
    return out
