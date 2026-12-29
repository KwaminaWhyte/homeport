"""Writes the C of a 64-bit program and its DLLs. convert.py hands it every program for 64-bit x86; see docs/64-bit.md.

Generated code never holds an address of the program: it adds IMAGE, the place where the module was loaded, to an rva."""
import gc, os, re, sys
import flags as flags32
from convert import BRIDGED_LIBRARIES, PER_FILE, UNSUPPORTED_LIBRARIES, discover_modules, module_library, parse_forwarder
from flags import Flags
from program64 import MACHINE, Program64, machine_of, shared
from unwind64 import scope_places
from x64_to_c import MACROS64, register_lines

HERE = os.path.dirname(os.path.abspath(__file__))
HEAD = '/* Generated from the original program by convert64.py. Do not edit or share. */\n'
# Microsoft's C runtime comes from the bridge. A game that ships its own copy ships only the parts that Windows may lack.
BRIDGED64 = BRIDGED_LIBRARIES | {'ucrtbase', 'vcruntime140', 'vcruntime140_1', 'xinput1_1', 'xinput1_2', 'xinput1_3', 'xinput1_4', 'xinput9_1_0', 'dbghelp',
                                 'opengl32', 'usp10', 'winhttp', 'setupapi', 'cfgmgr32'}
MEMORY = re.compile(r'\bM(8|16|32|64|F32|F64|X)\(')


def is_bridged(key):
    key = key.lower()
    return key in BRIDGED64 or key.startswith(('d3dx9_', 'xaudio2_', 'x3daudio1_', 'xapofx1_', 'api-ms-win-', 'ext-ms-'))


def bridge_names():
    """The Windows calls that a 64-bit program can make, read from the bridge's sources."""
    names = set()
    for file in os.listdir(HERE):
        if '64' in file and file.endswith(('.cpp', '.inc')):
            with open(f'{HERE}/{file}', encoding='utf-8') as f:
                text = f.read()
            names.update(re.findall(r'\b(?:CALL|OWN|RAW|DATA)64\((\w+)[,)]', text))
            names.update(re.findall(r'\bCLOCK64\(\w+, (\w+)\)', text))
            names.update(re.findall(r'\{"([^\":]+)",\s*(?!nullptr)', text))
            names.update(re.findall(r'\b(?:SAME|FORM|FORMRAW|ABSENT)64\("?([^",\s]+)"?,', text))
            for number, name in re.findall(r'\bNUMBERED\("(\d+)", (\w+)\)', text): names.update((name, f'WS2_32#{number}'))
            for kind, *both in re.findall(r'\b(BOTH|BOTHRAW|KIND|NUMBER|PLAIN|DIGITS)64\("(\w+)", "(\w+)"', text):
                names.update(both, (f'{name}_s' for name in both) if kind == 'DIGITS' else ())
            for name in re.findall(r'\bMATH[12]\((\w+)\)', text): names.update((name, f'{name}f'))
    return names


class Flags64(Flags):
    """One module at a time: a call into another one goes through a pointer, and no compiler lets flags cross that."""

    @staticmethod
    def is_table(p, f): return False


def scope_edges(p, start):
    """Where the __try blocks of a function begin and end, or an empty set. There a fault must know how far the code has come."""
    ours, edges = p.owner(start), set()
    if ours is not None:
        for begin, _ in p.function_ranges[ours]:
            parts = p.parts[begin]
            if parts.handler and scope_places(p, begin, parts.data):
                count = p.int32(parts.data)
                for i in range(count):
                    edges |= {p.int32(parts.data + 4 + i * 16), p.int32(parts.data + 8 + i * 16)}
    return edges


def write_function(p, start, problems, flags):
    body = p.functions[start]
    order = sorted(body)
    following = dict(zip(order, order[1:]))
    edges = scope_edges(p, start)
    targets = {start}
    for a in order:
        if ins := body[a]:
            targets.update(p.jumps(ins))
            if ins.kind not in ('jmp', 'end') and following.get(a) != ins.after:
                targets.add(ins.after)
    out = []
    if order[0] != start:
        out.append(f'    goto L_{start:08x};')

    def looks(t, at):
        """Whether the loop from t to the jump at `at` only reads: nothing in it changes memory or calls."""
        while t < at:
            if not (ins := body.get(t)) or not ins.quiet: return False
            t = ins.after
        return t == at

    def go(t, at=0):
        if t in body:
            if not p.threads or t > at: return f'goto L_{t:08x};'
            return f'{{ {f"LOOK(0x{at:x}u)" if looks(t, at) else "LOOP"}; goto L_{t:08x}; }}'
        if t in p.functions:
            return f'GO({p.prefix}_{t:08x}, {flags.at_start[t]});'
        return f'{{ SAVE; missing64(c,IMAGE+0x{t & 0xffffffff:x}u); }}'

    for a in order:
        ins = body[a]
        if a in targets:
            out.append(f'L_{a:08x}:;')
        if edges and (a in targets or a in edges):
            out.append(f'    AT(0x{a:x}u);')
        if not ins:
            problems.append((a, 'not an instruction'))
            out.append(f'    SAVE; unsupported64(IMAGE+0x{a:x}u,"?"); return;')
            continue
        if ins.problem:
            problems.append((a, ins.problem))
        if ins.kind == 'call':
            if ins.call is not None:
                act = f'{p.prefix}_{ins.call:08x}(c);' if ins.call in p.functions else f'missing64(c,IMAGE+0x{ins.call & 0xffffffff:x}u);'
            elif ins.slot is not None and ins.slot in p.import_numbers:
                act = f'call_import64(c,{p.import_numbers[ins.slot]}u);'
            else:
                act = 'call_guest64(c,t);'
            line = f'PUSH(IMAGE+0x{ins.after:x}u); SAVE_FOR({flags.called(start, ins)}); {act}'
            if act.endswith('c,t);'): line = f'{{ uint64_t t={ins.text}; {line} }}'
            line += f' CALLED(0x{ins.after:x}u, {flags.after[start, ins.after]});'
        elif ins.kind == 'jmp' and ins.jumps:
            line = go(ins.jumps[0], a)
        elif ins.kind == 'jmp':
            cases = ' '.join(f'case 0x{t:x}u: {go(t, a)}' for t in sorted(set(p.jumps(ins))))
            if ins.slot is not None and ins.slot in p.import_numbers: line = f'JUMP_IMPORT({p.import_numbers[ins.slot]}u);'
            elif cases: line = f'{{ uint64_t t={ins.text}; switch(t-IMAGE){{ {cases} default: JUMP(t); }} }}'
            else: line = f'JUMP({ins.text});'
        elif ins.kind == 'branch':
            line = f'if({ins.text}) {go(ins.jumps[0], a)}'
        else:
            line = ins.text
        out.append(f'    {line}')
        if ins.kind not in ('jmp', 'end') and following.get(a) != ins.after:
            out.append(f'    {go(ins.after)}')
    text = '\n'.join(out)
    if edges: text = MEMORY.sub(r'MV\1(', text)  # what is read counts even if nobody uses it: it may fault
    return [*register_lines(text), f'void {p.prefix}_{start:08x}(Cpu64 *c)', '{', f'    ENTRY({flags.at_start[start]}, {flags.returned(start)}, {flags.jumped()});', text, '}']


def load_order(modules, dependencies):
    """Windows starts a DLL after those it imports."""
    ordered, remaining = [], list(modules)
    while remaining:
        ready = [m for m in remaining if all(d in ordered for d in dependencies(m))] or remaining[:1]
        ordered += ready
        remaining = [m for m in remaining if m not in ready]
    return ordered


def c_text(text):
    return '"' + text.replace('\\', '\\\\').replace('"', '\\"') + '"'


def write_module(p, number, needed, startup):
    """program.c's part about one module."""
    tls = p.tls or (0, 0, 0, 0)
    n, name = number, os.path.basename(p.path)
    lines = [f'static const GuestFunction64 functions_{n}[] = {{', *(f'    {{0x{f:x}u, {p.prefix}_{f:08x}}},' for f in sorted(p.functions)), '    {0xffffffffu, 0}};']
    lines += [f'static const uint32_t callbacks_{n}[] = {{{"".join(f"0x{v:x}u, " for v in p.callbacks)}0}};',
              f'static const uint32_t needed_{n}[] = {{{"".join(f"{v}u, " for v in needed)}0}};']
    data, size = ('kit_program_resources', '&kit_program_resources_size') if not n else (f'guest_module_{n}', f'&guest_module_{n}_size')
    row = (f'    {{{c_text(name)}, {data}, {size}, 0x{p.base:x}ull, 0x{p.size:x}u, 0x{p.entry:x}u, functions_{n}, {len(p.functions)}u, callbacks_{n}, needed_{n}, {len(needed)}u, '
           f'{int(startup)}, {{0x{tls[0]:x}u, 0x{tls[1]:x}u, 0x{tls[2]:x}u, 0x{tls[3]:x}u}}}},')
    return lines, row


def module_data(path, number):
    """The DLL's own file, put into the program as it is."""
    place = os.path.abspath(path).replace('\\', '\\\\').replace('"', '\\"')
    return (HEAD + '__asm__(".section __TEXT,__const\\n.p2align 4\\n.globl _guest_module_%d\\n_guest_module_%d:\\n"\n    ".incbin " %s "\\n_guest_module_%d_end:\\n.p2align 3\\n"\n'
            '    ".globl _guest_module_%d_size\\n_guest_module_%d_size:\\n.quad _guest_module_%d_end - _guest_module_%d\\n.text\\n");\n'
            % (number, number, c_text(f'"{place}"'), number, number, number, number, number))


def convert(a):
    gc.disable()  # millions of small objects, nearly all kept to the end: looking for lost ones takes a third of the time
    flags32.learn(MACROS64)
    p = Program64(a.exe)
    modules = discover_modules(a.exe, p, a.module, Program64, is_bridged, lambda path: machine_of(path) == MACHINE)
    by_library = {module_library(m.path): m for m in modules}

    def dependencies(m):
        names = {library for library, _ in m.imports.values()} | m.forward_libraries()
        return [by_library[n] for n in sorted(names) if n in by_library and by_library[n] is not m]

    modules = load_order(modules, dependencies)
    everyone = [p, *modules]
    starting, todo = set(), dependencies(p)
    while todo:
        if (m := todo.pop()) not in starting:
            starting.add(m)
            todo += dependencies(m)
    bridges, imports, linked = bridge_names(), [], []
    for number, owner in enumerate(everyone):
        owner.number, owner.prefix, owner.import_numbers = number, f'sub{number or ""}', {}
    for owner in everyone:
        for slot, (library, name) in sorted(owner.imports.items()):
            target, symbol = by_library.get(library), name
            if target:
                kind, *value = resolve_export(target, name, by_library, bridges, owner.path)
                if kind == 'linked':
                    linked.append((owner.number, slot, *value))
                    continue
                library, symbol = value
            owner.import_numbers[slot] = len(imports)
            imports.append((owner.number, slot, library, symbol))
        owner.find({*(a.start if owner is p else ()), *owner.export_starts()})
    if any(owner.threads for owner in everyone):
        for owner in everyone: owner.threads = True

    written = {'program.h': ''.join(f'__attribute__((noinline)) void {o.prefix}_{n:08x}(Cpu64 *c);\n' for o in everyone for n in sorted(o.functions))}
    count, problems, files = 0, [], 0
    for owner in everyone:
        flags, found = Flags64([owner]), []
        head = HEAD + f'#include "guest64.h"\n#include "flow64.h"\n#include "program.h"\n#define IMAGE guest_image[{owner.number}]\n\n'
        parts, size = [[]], 0
        for n in sorted(owner.functions):
            if size > PER_FILE: parts, size = [*parts, []], 0
            parts[-1].append(n)
            size += len(owner.functions[n])

        def write_file(functions):
            wrong = []
            return ''.join('\n'.join(write_function(owner, n, wrong, flags)) + '\n\n' for n in functions), wrong
        small = len(parts) < 8  # not worth other processes
        for text, wrong in (map if small else shared)(write_file, [part for part in parts if part]):
            written[f'code_{files:03}.c'] = head + text
            found += wrong
            files += 1
        count += sum(len(b) for b in owner.functions.values())
        problems += [(owner.number, *found_one) for found_one in found]
    lines, rows = [], []
    for owner in everyone:
        more, row = write_module(owner, owner.number, [d.number for d in dependencies(owner)], owner in starting)
        lines += more
        rows.append(row)
        if owner.number:
            written[f'module_{owner.number}.c'] = module_data(owner.path, owner.number)
            lines.insert(0, f'extern const unsigned char guest_module_{owner.number}[]; extern const size_t guest_module_{owner.number}_size;')
    written['program.c'] = '\n'.join([
        HEAD + '#include "runtime64.h"\n#include "program.h"\n', *lines, '', 'const GuestModule64 guest_modules64[] = {', *rows, '};',
        f'const size_t guest_module_count64 = {len(everyone)};', 'const GuestImport64 guest_imports64[] = {',
        *(f'    {{{n}u, 0x{slot:x}u, {c_text(library)}, {c_text(name)}}},' for n, slot, library, name in imports), '    {0, 0, 0, 0}};',
        f'const size_t guest_import_count64 = {len(imports)};', 'const GuestLink64 guest_links64[] = {',
        *(f'    {{{n}u, 0x{slot:x}u, {m}u, 0x{rva:x}u}},' for n, slot, m, rva in linked), '    {0, 0, 0, 0}};',
        f'const size_t guest_link_count64 = {len(linked)};', f'const uint64_t guest_stack_size64 = 0x{p.pe.OPTIONAL_HEADER.SizeOfStackReserve:x}u;', ''])
    os.makedirs(a.out, exist_ok=True)
    for old in os.listdir(a.out):
        if old not in written and os.path.isfile(f"{a.out}/{old}"): os.remove(f'{a.out}/{old}')
    for name, text in written.items():  # leave unchanged files alone, so they are not compiled again
        path = f'{a.out}/{name}'
        if not os.path.exists(path) or open(path).read() != text:
            with open(path, 'w') as f: f.write(text)
    functions, tables = sum(len(o.functions) for o in everyone), sum(len(o.tables) for o in everyone)
    unmade = sorted({name if name[0] != '#' else library + name for _, _, library, name in imports} - bridges)
    print(f'64-bit: {functions} functions ({sum(o.guessed for o in everyone)} not listed in the program), {count} instructions, {tables} jump tables, '
          f'{len(imports)} Windows calls, {len(set(problems))} instructions not translated'
          + (f', {len(modules)} DLLs: ' + ', '.join(os.path.basename(m.path) for m in modules) if modules else '')
          + (f'; {len(unmade)} calls the bridge lacks: ' + ', '.join(unmade[:12]) + (' ...' if len(unmade) > 12 else '') if unmade else ''))
    with open(f'{a.out}.log', 'w') as f:
        f.writelines(f'{module} 0x{at:x} {what}\n' for module, at, what in sorted(set(problems)))
        f.writelines(f'not in the bridge: {name}\n' for name in unmade)


def resolve_export(module, symbol, by_library, bridges, owner, depth=0):
    """Where an import from a converted DLL goes: ('linked', module number, rva), or ('import', library, name) through a forwarder."""
    entry = module.export_at(symbol)
    if entry is None:
        sys.exit(f'{owner}: {module.library} does not export {symbol}')
    label, _, rva, forward = entry
    if forward is None:
        return 'linked', module.number, rva
    try:
        library, name = parse_forwarder(forward)
    except ValueError:
        sys.exit(f'{owner}: {module.library} export {label} has a malformed forwarder "{forward}"')
    if depth > 16:
        sys.exit(f'{owner}: {module.library} export {label} forwards to {forward}, which loops back to itself')
    if library in by_library:
        return resolve_export(by_library[library], name, by_library, bridges, owner, depth + 1)
    if not is_bridged(library):
        why = UNSUPPORTED_LIBRARIES.get(library.lower(), f'{library} is not a converted module or a bridged library')
        sys.exit(f'{owner}: {module.library} export {label} forwards to {forward}: {why}')
    return 'import', library, name
