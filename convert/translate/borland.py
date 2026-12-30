"""What Borland's compilers (Delphi and C++Builder) keep between a program's code, and the code that only it leads to.

Their exception handlers begin with a jump into Borland's library, which goes on right behind that jump: with the finally or
except part, or for `except on` with a list of classes and the code for each. Delphi also puts its classes, their tables of
methods, its types, strings and the list of its units between the functions. All of these are read here, so that every method and
every part of a try is found, and data is not taken for code. The layouts are those that the compilers' own listings and the
documented System unit show."""
import re, struct

HANDLER = re.compile(rb'\x68(.{4})(?=\x64\xff[\x30-\x33\x36\x37])', re.S)  # push handler; push fs:[a register]
OTHER_STACK = b'\x8b\x24\x24', b'\x8b\x64\x24', b'\x8b\xa4\x24'  # mov esp, [esp + a number]
JUMP = 5            # bytes of the jump that a handler begins with
MOST = 4096         # classes in one `except`, or methods in one class
NAMES = re.compile(rb'[\x21-\x7e\x80-\xff]+')

# Where a class's own entries lie before its address: the distance from the entry that holds the address itself. Then follow
# the tables of interfaces, automation, initialisation, type, fields, methods, dynamic methods, and the name, size and parent.
SELVES = {64: 'Delphi 2', 76: 'Delphi 3 to 2007', 88: 'Delphi 2009 and later'}
INTERFACES, AUTOMATION, INITIAL, TYPE, FIELDS, METHODS, DYNAMIC, NAME, SIZE, PARENT, VIRTUAL = range(4, 48, 4)


def unwinds_for_its_caller(p, start, a, body):
    """Whether the call at a, in the function at start, is one of RtlUnwind whose four arguments the function did not all push
    itself. Digital Mars's libraries call a piece of the same function for that, so that the address it would return to is one of them.
    Then all four are taken, and what follows the call goes on with the stack of the function around it."""
    i = a - p.base
    if p.image[i] == 0xe8:
        i = struct.unpack_from('<i', p.image, i + 1)[0] + i + 5
        if not 0 <= i < len(p.image) - 6 or p.image[i:i + 2] != b'\xff\x25': return False
    elif p.image[i:i + 2] != b'\xff\x15': return False
    if p.imports.get(struct.unpack_from('<I', p.image, i + 2)[0], ('', ''))[1] != 'RtlUnwind': return False
    codes = [p.image[b - p.base:b - p.base + 2] for b in body if start <= b < a]
    return sum(c[0] >> 3 == 10 or c[0] in (0x68, 0x6a) or c[0] == 0xff and c[1] >> 3 & 7 == 6 for c in codes) < 4


class Borland:
    """The tables of one program or DLL. `found`: a Borland compiler made it. `starts`: the methods of its classes."""

    def __init__(self, p):
        self.p, self.starts, self.taken, self.behind, self.found = p, set(), {}, set(), False
        self.calls, self.calls_in, self.other_stack, self.library = {}, {}, {}, set()
        for lo, hi in p.code:
            self.classes(lo, hi)
            if not self.starts and any(self.after_jump(struct.unpack('<I', m[1])[0]) for m in HANDLER.finditer(p.image, lo - p.base, hi - p.base)):
                self.found = True
        self.found |= bool(self.starts)
        self.behind.clear()
        # A table for `jmp [register*4 + table]` lies right behind that jump, which may not have been reached yet.
        self.tables = {p.dword(a) for a in p.relocated if p.image[a - p.base - 3:a - p.base - 1] == b'\xff\x24'} if self.found else set()

    # -- Reading --

    def byte(self, a):
        i = a - self.p.base
        return self.p.image[i] if 0 <= i < len(self.p.image) else 0

    def word(self, a): return self.byte(a) | self.byte(a + 1) << 8

    def inside(self, a): return self.p.base <= a < self.p.base + len(self.p.image)

    def take(self, lo, hi):
        """This is data. By pages, so that looking one up is quick."""
        for page in range(lo >> 8, (hi - 1 >> 8) + 1):
            self.taken.setdefault(page, []).append((lo, hi))

    def is_data(self, a):
        if a in self.tables or any(lo <= a < hi for lo, hi in self.taken.get(a >> 8, ())):
            return True
        return self.is_text(a) or self.is_type(a)

    def is_text(self, a):
        """A constant string: a count of uses of -1, its length, the letters and a 0."""
        dword = self.p.dword
        if dword(a - 8) != 0xffffffff or not 0 < (length := dword(a - 4) or 0) < 1 << 20:
            return False
        return self.byte(a + length) == 0 or self.word(a + 2 * length) == 0

    def is_type(self, a):
        """A type's description, behind a pointer to it: its kind and its name. Or that pointer."""
        at = a if self.p.dword(a - 4) == a else a + 4 if self.p.dword(a) == a + 4 else None
        return at is not None and self.byte(at) < 32 and self.is_name(at + 1)

    def is_name(self, a):
        size, i = self.byte(a), a + 1 - self.p.base
        return size > 0 and NAMES.fullmatch(self.p.image, i, i + size) is not None

    # -- Handlers --

    def handler(self, a):
        """The code that Borland's library goes to behind the handler that the instruction at a sets up."""
        found = HANDLER.match(self.p.image, a - self.p.base) if self.found else None
        return self.after_jump(struct.unpack('<I', found[1])[0]) if found else ()

    def target(self, jump): return jump + JUMP + struct.unpack('<i', self.p.image[jump + 1 - self.p.base:jump + JUMP - self.p.base])[0]

    def handlers(self, mentioned):
        """The library sets some up in other ways than by a push. They jump to the same places."""
        return {code for a in mentioned if self.byte(a) == 0xe9 and self.p.is_code(a) and self.target(a) in self.library for code in self.after_jump(a)}

    def is_code(self, a):
        """Whether an address that the program mentions is code. With a list for relocation, that would hold for every one in the
        program of another compiler."""
        return not self.is_data(a) and self.p.plausible(a)

    def after_jump(self, handler):
        if handler in self.behind or self.byte(handler) != 0xe9 or not self.p.is_code(handler):
            return ()
        self.behind.add(handler)
        self.library.add(self.target(handler))
        a, dword = handler + JUMP, self.p.dword
        count = dword(a) or 0
        if 0 < count <= MOST:       # pairs of a class, 0 for `else`, and the code for it
            pairs = [(dword(a + 4 + i * 8), dword(a + 8 + i * 8)) for i in range(count)]
            if all(code and self.p.is_code(code) and (not kind or self.inside(kind)) for kind, code in pairs):
                self.take(a, a + 4 + count * 8)
                return [code for _, code in pairs]
        if not self.p.plausible(a): return ()
        # Behind a finally's jump back to its code follows what comes after it. That code ends in a return there, to an address
        # pushed before. In a program's last function it is a call that ends the program, with anything behind it.
        after = a + {0xeb: 2, 0xe9: 5}.get(self.byte(a), 0)
        pushed = after > a and self.p.image.rfind(b'\x68' + struct.pack('<I', after), max(0, handler - self.p.base - 0x10000), handler - self.p.base) >= 0
        return (a, after) if pushed else (a,)

    def follow(self, function, a, ins):
        if ins.call: self.calls.setdefault(ins.call, set()).add(ins.after)
        if ins.kind == 'call': self.calls_in.setdefault(function, set()).add(ins.after)
        if self.p.image.startswith(OTHER_STACK, a - self.p.base): self.other_stack[function] = min(a, self.other_stack.get(function, a))

    def behind_calls(self):
        """An except part ends with a call that takes it off the stack, back to where its try was. So what follows that call is
        gone on with there, and not by the call's return. The same goes for the calls that it makes itself on that stack."""
        return ({a for f in self.other_stack for a in self.calls.get(f, ())} |
                {a for f, moved in self.other_stack.items() for a in self.calls_in.get(f, ()) if a > moved})

    # -- Classes --

    def classes(self, lo, hi):
        first = lo + -lo % 4
        i, count = first - self.p.base, (min(hi, self.p.base + len(self.p.image)) - first) // 4
        if count <= 0:
            return
        for n, value in enumerate(struct.unpack_from(f'<{count}I', self.p.image, i)):
            if value - (first + n * 4) in SELVES and self.is_class(first + n * 4, value):
                self.read_class(first + n * 4, value)

    def is_class(self, at, address):
        dword = self.p.dword
        name, size, parent = dword(at + NAME), dword(at + SIZE), dword(at + PARENT)
        if not name or not self.p.is_code(name) or not self.is_name(name) or not 0 < (size or 0) < 1 << 24:
            return False
        if parent and not self.inside(parent):
            return False
        return all(self.p.is_code(m) for m in struct.unpack_from(f'<{(address - at - VIRTUAL) // 4}I', self.p.image, at + VIRTUAL - self.p.base) if m)

    def read_class(self, at, address):
        dword = self.p.dword
        tables = [dword(at + i) for i in (INTERFACES, AUTOMATION, INITIAL, TYPE, FIELDS, METHODS, DYNAMIC, NAME)]
        # Its virtual methods end where the first of its tables begins.
        end = min((t for t in tables if t and t >= address), default=address)
        methods = [dword(a) for a in range(at + VIRTUAL, min(end, address + 4 * MOST) - 3, 4)]
        self.starts.update(m for m in methods if m and self.p.is_code(m))
        self.take(at, end)
        self.take(tables[-1], tables[-1] + 1 + self.byte(tables[-1]))
        interfaces, _, initial, _, fields, published, dynamic, _ = tables
        if interfaces: self.read_interfaces(interfaces)
        if dynamic and self.p.is_code(dynamic): self.read_dynamic(dynamic)
        if published and self.p.is_code(published): self.read_published(published)
        if initial and self.p.is_code(initial): self.take(initial, initial + 2)
        if fields and self.p.is_code(fields): self.take(fields, fields + 6)

    def read_dynamic(self, a):
        """A count, a number of 2 bytes for each method, then their addresses. Those of the program's own code are never 0."""
        count = self.word(a)
        places = [self.p.dword(a + 2 + count * 2 + i * 4) for i in range(count)]
        if count <= MOST and all(m is not None and (not m or self.p.is_code(m)) for m in places):
            self.starts.update(m for m in places if m)
            self.take(a, a + 2 + count * 6)

    def read_published(self, a):
        """A count, then for each method the size of its entry, its address and its name."""
        at, found = a + 2, []
        for _ in range(self.word(a)):
            size, method = self.word(at), self.p.dword(at + 2)
            if size < 7 or not method or not self.p.is_code(method) or not self.is_name(at + 6): return
            found.append(method)
            at += size
        self.starts.update(found)
        self.take(a, at)

    def read_interfaces(self, a):
        """A count, then for each interface its GUID, its table of methods, where it lies in the object, and how to get it."""
        count = self.p.dword(a) or 0
        if not (self.p.is_code(a) and 0 < count <= 256): return
        self.take(a, a + 4 + count * 28)
        for i in range(count):
            table = self.p.dword(a + 4 + i * 28 + 16)
            if not table or not self.p.is_code(table) or not self.p.is_code(self.p.dword(table) or 0): continue
            at = table
            while at < a and self.p.is_code(self.p.dword(at) or 0) and (not self.p.relocated or at in self.p.relocated):
                self.starts.add(self.p.dword(at))
                at += 4
            self.take(table, at)

    # -- The list of units --

    def units(self, a):
        """The code that starts and ends each unit, when this is their list: a count and where the pairs begin."""
        dword, count = self.p.dword, self.p.dword(a) or 0
        table = dword(a + 4) or 0
        if not 0 < count <= MOST or not a + 8 <= table <= a + 64: return ()
        code = [dword(table + i * 4) for i in range(count * 2)]
        if not all(c is not None and (not c or self.p.is_code(c)) for c in code): return ()
        self.take(a, table + count * 8)
        return [c for c in code if c]
