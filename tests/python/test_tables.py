#!/usr/bin/env python3
"""Jump tables: what lies right behind one, and which of several a jump in a 64-bit program reads. And the places where exceptions
carry on, which the tables of GCC and Clang name. And that an instruction which stands in a program twice means the same as one alone."""
import os, struct, sys, tempfile, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert', 'translate'), os.path.join(ROOT, 'tests', 'python')]
import capstone
import convert, program64, unwind64
from test_converter import minimal_pe

START, TABLE = 0x401000, 0x401040


def word(value): return struct.pack('<I', value)


def program(behind, pointer=None, index_bytes=None, before=0):
    """jmp [eax*4 + TABLE] with three cases, and `behind` right after the table. `before` words of the table lie before its base."""
    code = b''
    if pointer: code += b'\xc7\x05' + word(0x402000) + word(pointer)          # mov [0x402000], pointer
    if index_bytes: code += b'\x33\xc9\x8a\x88' + word(index_bytes) + b'\x8b\xc1'  # xor ecx, ecx; mov cl, [eax + bytes]; mov eax, ecx
    code += b'\xff\x24\x85' + word(TABLE)
    cases = [START + len(code) + i for i in range(3)]
    code = (code + b'\xc3' * 3).ljust(TABLE - START - 4 * before, b'\x90')
    code += b''.join(word(cases[0]) for _ in range(before)) + b''.join(map(word, cases)) + behind
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, 'program.exe')
        with open(path, 'wb') as f: f.write(minimal_pe(code=code.ljust(0x200, b'\xcc')))
        p = convert.Program(path)
        p.find([])
        return p


class BehindTables(unittest.TestCase):
    end = TABLE + 12
    function = b'\x33\xc0\xc3'  # xor eax, eax; ret

    def test_a_function_after_the_padding(self):
        for before in (0, 4, 8):  # words before the base do not make the table end later
            for padding in range(0, 16, 4):
                p = program(b'\x90' * padding + self.function, pointer=self.end + padding, before=before)
                self.assertIn(self.end + padding, p.starts, (before, padding))

    def test_the_bytes_that_choose_a_case(self):
        for first in (0, 1, 2):  # they can look like code whatever they begin with
            p = program(bytes([first, 0, 0, 1, 1, 2, 2, 0]) + b'\xc3' * 8, index_bytes=self.end)
            self.assertTrue(p.plausible(self.end))
            self.assertEqual(p.starts, {START}, first)


def wide(code, size=0x3000, at=0x1000):
    """A 64-bit program that is one function."""
    p = program64.Program64.__new__(program64.Program64)
    p.image, p.size, p.base = (bytes(at) + code).ljust(size, b'\0'), size, 0x140000000
    p.code, p.ranges, p.range_starts, p.function_ranges = [(at, at + len(code))], [(at, at + len(code), at)], [at], {at: [(at, at + len(code))]}
    p.imports, p.relocated, p.known, p.switches, p.tables, p.starts = {}, set(), {}, {}, {}, {at}
    p.md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    p.md.detail = True
    return p


class LoadedLongBefore(unittest.TestCase):
    """Two tables, loaded into registers at the start of the function. The jump, far below, reads the one in r12."""
    FIRST, SECOND, CASES = 0x1200, 0x1220, 0x1180
    JUMP = bytes.fromhex('83fa02 7709 4d630c94 4d01e1 41ffe1 c3')   # cmp edx, 2; ja to the ret; movsxd r9, [r12+rdx*4]; add r9, r12; jmp r9; ret

    def walk(self, *loads):
        code = b''
        for one in loads:
            load, table = one if isinstance(one, tuple) else (one, None)
            code += load + (word(table - 0x1000 - len(code) - len(load) - 4) if table else b'')
        code = ((code + b'\x90' * 60 + self.JUMP).ljust(0x180, b'\xcc') + b'\xc3' * 6).ljust(0x200, b'\xcc')
        for table, first in ((self.FIRST, 0), (self.SECOND, 3)):
            code = code.ljust(table - 0x1000, b'\xcc') + b''.join(struct.pack('<i', self.CASES + first + i - table) for i in range(3))
        p = wide(code)
        return {a - self.CASES for a in p.walk(0x1000) if a >= self.CASES}

    R12, R13 = bytes.fromhex('4c8d25'), bytes.fromhex('4c8d2d')     # lea r12, [rip + ...]; lea r13, [rip + ...]

    def test_the_register_tells_which(self):
        self.assertEqual(self.walk((self.R12, self.FIRST), (self.R13, self.SECOND)), {0, 1, 2})
        self.assertEqual(self.walk((self.R12, self.SECOND), (self.R13, self.FIRST)), {3, 4, 5})

    def test_only_the_last_load_counts(self):
        self.assertEqual(self.walk((self.R12, self.FIRST), (self.R12, self.SECOND)), {3, 4, 5})

    def test_two_ways_with_a_table_each(self):
        test_and_skip = bytes.fromhex('85c9 7509')     # test ecx, ecx; jne over the load and the jump after it
        self.assertEqual(self.walk(test_and_skip, (self.R12, self.FIRST), b'\xeb\x07', (self.R12, self.SECOND)), {0, 1, 2, 3, 4, 5})


    def test_a_table_of_unknown_size_ends_where_another_begins(self):
        table = struct.pack('<6i', *range(-0x40, -0x3a)) + b'\xcc' * 8
        p = wide(b'\xc3' * 0x40 + table)
        self.assertEqual(len(p.entries(0x1000, 0x1040, 0x1040, None, False)), 6)
        p = wide((self.R12 + word(0x1040 - 0x1007) + self.R13 + word(0x104c - 0x100e)).ljust(0x40, b'\xc3') + table)  # some code loads them
        self.assertEqual(p.loaded, {0x1040, 0x104c})
        self.assertEqual(len(p.entries(0x1000, 0x1040, 0x1040, None, False)), 3)
        self.assertEqual(len(p.entries(0x1000, 0x1040, 0x1040, 5, False)), 5)     # a comparison told the size


class ThroughBytes(unittest.TestCase):
    """The number goes through a table of bytes, and the image's start is in r13: movzx can name the two registers in either order."""
    BYTES, TABLE, CASES = 0x1300, 0x1200, 0x1180

    def walk(self, movzx):
        code = bytes.fromhex('4c8d2d') + struct.pack('<i', -0x1007)       # lea r13, [the image's start]
        code += bytes.fromhex('4c8d25') + word(0x1400 - 0x100e)           # lea r12, [another thing]
        code += b'\x90' * 40 + bytes.fromhex('83f805 7718 4898') + movzx + word(self.BYTES)    # cmp eax, 5; ja to the ret; cdqe
        code += bytes.fromhex('418b9485') + word(self.TABLE) + bytes.fromhex('4c01ea ffe2 c3')  # mov edx, [r13+rax*4+TABLE]; add rdx, r13; jmp rdx
        code = (code.ljust(0x180, b'\xcc') + b'\xc3' * 8).ljust(0x200, b'\xcc')
        code += b''.join(word(self.CASES + i) for i in range(6))          # the last two belong to something else
        code = code.ljust(0x300, b'\xcc') + bytes([0, 1, 3, 2, 1, 0])
        return {a - self.CASES for a in wide(code).walk(0x1000) if self.CASES <= a < self.CASES + 8}

    def test_the_number_is_the_index(self):
        self.assertEqual(self.walk(bytes.fromhex('410fb68405')), {0, 1, 2, 3})    # movzx eax, byte ptr [r13+rax+BYTES]

    def test_the_number_is_the_base(self):
        self.assertEqual(self.walk(bytes.fromhex('420fb68428')), {0, 1, 2, 3})    # movzx eax, byte ptr [rax+r13+BYTES]


class Landings(unittest.TestCase):
    """The table of __gxx_personality_seh0."""
    TABLE = 0x2000

    def places(self, table):
        p = wide(b'\x90' * 0x200)
        p.image = p.image[:self.TABLE] + table.ljust(0x100, b'\0') + p.image[self.TABLE + 0x100:]
        return unwind64.code_places(p, 0x1000, unwind64.Parts(None, 0x1001, self.TABLE))[1]

    def test_each_call_that_may_throw(self):
        calls = bytes([0, 5, 0, 0,  0x10, 5, 0x90, 1, 1,  0x20, 5, 0x40, 0])      # start, length, landing (0x90 1 is 0x90), action
        self.assertEqual(self.places(b'\xff\xff\x01' + bytes([len(calls)]) + calls), {0x1090, 0x1040})
        self.assertEqual(self.places(b'\xff\x9b\x15\x01' + bytes([len(calls)]) + calls), {0x1090, 0x1040})

    def test_what_is_not_such_a_table(self):
        for table in (b'\xff\xff\x01\x04\x00\x05\xff\x7f\x00', b'\xff\xff\x03\x04\x00\x05\x40\x00', b'\xff\xff\x01\x03\x00\x05\x40\x00', b'\x00' * 8):
            self.assertEqual(self.places(table), set())


class TheSameBytesAgain(unittest.TestCase):
    """translate_part looks at the same bytes only once. What depends on where they stand must still be right the second time."""
    ONCE = ['4889c8', '8b4c2408', 'c3', '7402', '0f8410000000', 'e810000000', 'e9f0ffffff', 'ebfe', 'e302', 'e2fc', '66e90000',  # plain; jumps and calls
            '488d0510000000', '8b0510000000', 'ff1510000000', 'ff2510000000', 'c70510000000 07000000', '48c705100000000700 0000',        # counted from where they lie
            '48b80010004001000000', '48b80000000000000100', '48a10020004001000000', '48f7f1', 'f7f9', 'cc', '0f0b', 'cd29', 'f4', '0f05',  # addresses, faults
            'ffe0', 'ffd0', 'f3c3', 'f2e810000000', '0f58c1', 'f30f5805 10000000', '48c784248000000001000000', 'f3a4', '90']

    def test_what_it_means(self):
        code = b''.join(map(bytes.fromhex, self.ONCE)) * 3
        for relocated in (), range(0x1000, 0x1000 + len(code), 7), range(0x1000, 0x1000 + len(code)):
            p = wide(code)
            p.sizes, p.patterns, p.relocated = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64), {}, set(relocated)
            alone = [program64.row_of(p.translate(raw)) for raw in p.md.disasm(code, 0x1000)]
            self.assertEqual(len(alone), 3 * len(self.ONCE))
            self.assertEqual(p.translate_part([(0x1000, 0x1000 + len(code))]), alone)
            self.assertGreater(sum(map(bool, p.patterns.values())), 15)
            for row in alone: self.assertEqual(program64.ALL(program64.made(row)), (*row, *program64.PLAIN) if len(row) == 4 else row)
            self.assertTrue(8 < sum(len(row) == 4 for row in alone) < len(alone))


if __name__ == '__main__':
    unittest.main()
