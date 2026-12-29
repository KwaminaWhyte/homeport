"""Which flags a function's callers and callees read. The others need not be stored at calls and returns, so the C compiler
leaves out the work of finding them.

The whole program is followed, over direct calls, jumps into other functions and returns. No calling convention is assumed:
a call through a pointer stores what any function reads at its start, and a return stores what is read after any call that
may have come here. What an instruction does to the flags is read from the C written for it."""
import collections, re

CF, ZF, SF, OF, PF = 1, 2, 4, 8, 16
ALL = 31
NAMES = {'cf': CF, 'zf': ZF, 'sf': SF, 'of': OF, 'pr': PF}
# The macros of guest.h that touch flags: what each reads, and what it always sets.
MACROS = {'PF': (PF, 0), 'FLAGS': (ALL, 0), 'RESULT': (0, ZF | SF | PF), 'ADC': (CF, ALL), 'SBB': (CF, ALL)}
MACROS.update(dict.fromkeys(('ADD', 'SUB', 'LOGIC', 'AND', 'OR', 'XOR'), (0, ALL)))
MACROS.update(dict.fromkeys(('MUL32', 'IMUL32', 'MUL16', 'IMUL16', 'MUL8', 'IMUL8'), (0, CF | OF)))
MACROS.update(dict.fromkeys(('SHL', 'SHR', 'SAR', 'SHLD', 'SHRD', 'ROL', 'ROR'), (0, 0)))  # a count of 0 sets nothing
MACROS.update(dict.fromkeys(('RCL', 'RCR'), (CF, 0)))
WORDS = re.compile(r'\b(?:(cf|zf|sf|of|pr)\b(\s*=(?!=))?|(' + '|'.join(MACROS) + r')\b|(if|while|for|do)\b)|(;)')
SHIFT = re.compile(r'\b(?:SHL|SHR|SAR)\(\d+,.*,0x([0-9a-f]+)u\)')
STACK_TOP = re.compile(r'PUSH\(|M32\(\(uint32_t\)\(esp\)\)=')


def learn(macros):
    """More macros, for a machine that has others than guest.h."""
    global WORDS
    MACROS.update(macros)
    WORDS = re.compile(r'\b(?:(cf|zf|sf|of|pr)\b(\s*=(?!=))?|(' + '|'.join(MACROS) + r')\b|(if|while|for|do)\b)|(;)')


def effect(text):
    """The flags that a piece of C reads before it sets them, and those it always sets.

    A fault counts for neither: the flags a handler of a division by zero would find are not kept."""
    reads = known = coming = 0
    sometimes = False
    for name, assigned, macro, control, end in WORDS.findall(text):
        if end:
            known |= coming
            coming = 0
        elif control:
            sometimes = True
        elif macro:
            read, sets = MACROS[macro]
            reads |= read & ~known
            if not sometimes: coming |= sets
        elif not assigned:
            reads |= NAMES[name] & ~known
        elif not sometimes:
            coming |= NAMES[name]
    known |= coming
    if (shift := SHIFT.search(text)) and int(shift[1], 16) & 31 and not sometimes: known = ALL
    if 'keep=cf;' in text: return reads & ~CF, known & ~CF  # inc and dec leave it as it was
    return reads, known


class Flags:
    """at_start[f]: read by f, or by what runs after it, before being set. at_return[f]: read after a return from f."""

    def __init__(self, programs):
        self.at_start, self.at_return, self.after = {}, {}, collections.defaultdict(int)
        self.by_pointer = self.after_pointer = self.anywhere = 0  # at the start of any function; after a call through a pointer; after any
        seen, functions = {}, []
        self.resumed, self.leaves = set(), set()  # what exceptions and longjmp may enter; what jumps by return
        for p in programs:
            for f, body in p.functions.items():
                self.at_start[f] = self.at_return[f] = 0
                if self.is_table(p, f): continue
                effects, before = {}, ''
                if f in p.pointed: self.resumed.add(f)
                for a in sorted(body):
                    ins = body[a]
                    if not ins: continue
                    if ins.text not in seen: seen[ins.text] = effect(ins.text) if ins.text else (0, 0)
                    effects[a] = seen[ins.text]
                    if ins.kind == 'end' and STACK_TOP.search(before): self.leaves.add(f)
                    before = ins.text or ''
                functions.append((p, f, body, effects))
        self.changed = True
        while self.changed:
            self.changed = False
            for function in functions:
                self.visit(*function)

    @staticmethod
    def is_table(p, f):
        """Whether addresses stand where a pointer seemed to lead to a function. As instructions they read flags at random."""
        return f in p.relocated or all(p.is_code(p.dword(f + i) or 0) for i in (0, 4, 8))

    def returned(self, f):
        if f in self.leaves: return self.at_return[f] | self.jumped()
        return self.at_return[f] | (self.anywhere if f in self.resumed else self.after_pointer)  # resumed, it returns for the function that was left

    def jumped(self):
        """At a jump through a pointer, which may also go to a place after a call."""
        return self.by_pointer | self.anywhere

    def called(self, f, ins):
        """What to store before a call. Windows leaves the flags alone here, so what is read after it counts too."""
        return self.at_start[ins.call] if ins.call in self.at_start else self.by_pointer | self.after[f, ins.after]

    def add(self, name, flags, key=None):
        store = self.__dict__ if key is None else getattr(self, name)
        where = name if key is None else key
        if flags & ~store.get(where, 0):
            store[where] = store.get(where, 0) | flags
            self.changed = True

    def visit(self, p, f, body, effects):
        for ins in body.values():
            if not ins: continue
            if ins.kind == 'call':
                live = self.live(p, f, body, effects, ins.after)
                self.after[f, ins.after] = live
                self.add('anywhere', live)
                if ins.call in self.at_return: self.add('at_return', live, ins.call)
                else: self.add('after_pointer', live)
                continue
            if ins.kind == 'jmp' and not ins.jumps: self.add('after_pointer', self.returned(f))
            for t in p.jumps(ins) + (() if ins.kind in ('jmp', 'end') else (ins.after,)):
                if t not in body and t in self.at_return: self.add('at_return', self.returned(f), t)
        live = self.live(p, f, body, effects, f)
        self.add('at_start', live, f)
        self.add('by_pointer', live)

    def live(self, p, f, body, effects, start):
        """The flags read from start on before they are set."""
        found, todo, seen = 0, [(start, ALL)], {}
        while todo:
            a, open_ = todo.pop()
            while open_ := open_ & ~found & ~seen.get(a, 0):
                seen[a] = seen.get(a, 0) | open_
                if a not in body:
                    found |= open_ & self.at_start.get(a, 0)
                    break
                if not (ins := body[a]): break
                reads, sets = effects[a]
                found |= reads & open_
                open_ &= ~sets
                if ins.kind == 'call':
                    if ins.call in self.at_start:
                        found |= open_ & self.at_start[ins.call]
                        break
                    found |= open_ & self.by_pointer
                elif ins.kind == 'end':
                    if ins.text.startswith('RETURN'): found |= open_ & self.returned(f)
                    break
                else:
                    if ins.kind == 'jmp' and not ins.jumps: found |= open_ & self.jumped()
                    todo += [(t, open_) for t in p.jumps(ins)]
                    if ins.kind == 'jmp': break
                a = ins.after
        return found


class Everything:
    """Every flag is read everywhere, for functions written on their own."""
    def returned(self, f): return ALL
    def jumped(self): return ALL
    def called(self, f, ins): return ALL
    class Always:
        def __getitem__(self, key): return ALL
    after = at_start = Always()
