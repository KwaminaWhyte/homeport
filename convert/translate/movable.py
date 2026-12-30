"""Functions that do the same wherever their bytes lie: no call, no jump that leaves them by a distance. A program may copy one and
run the copy, as sound mixers of around 2000 do. copies.c finds the function again by its bytes and runs what was converted."""

LEAST = 32  # bytes in one piece at the start: a shorter copy is over sooner, step by step, than it is found


def ranges(p, start):
    """The places of its instructions as (distance from its start, size), or None if it depends on where it lies. It may go on in another
    function: a compiler that keeps a pointer to its second byte, to look for its end, makes two of it."""
    body, out, todo = {}, [], [start]
    while todo:
        f = todo.pop()
        part = p.functions[f]
        if not part.get(f) or part[f].text.startswith('esp='): return None  # where an exception lands: it has its own address in it
        body.update(part)
        for ins in part.values():
            if not ins or ins.problem or ins.kind == 'call': return None
            for t in (*ins.jumps, *(() if ins.kind in ('jmp', 'end') else (ins.after,))):
                if t in body: continue
                if t not in p.functions: return None
                todo.append(t)
    for a in sorted(body):
        ins = body[a]
        if out and out[-1][0] + out[-1][1] == a - start: out[-1][1] += ins.after - a
        else: out.append([a - start, ins.after - a])
    return out if dict(out).get(0, 0) >= LEAST else None


def table(owners):
    """C for the list: each function's address, how many pieces it has, and the pieces. A 0 ends it."""
    rows = {start: found for p in owners for start in p.functions if (found := ranges(p, start))}
    lines = [f'    0x{start:x}u, {len(found)}u, ' + ' '.join(f'0x{at & 0xffffffff:x}u, 0x{size:x}u,' for at, size in found) for start, found in sorted(rows.items())]
    return 'const uint32_t guest_movable[] = {\n' + '\n'.join([*lines, '    0']) + '\n};\n'
