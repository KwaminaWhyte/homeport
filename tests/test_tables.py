#!/usr/bin/env python3
"""What lies right behind a jump table: a function that only a pointer reaches, or the smaller table of the same switch."""
import os, struct, sys, tempfile, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path[:0] = [os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'tests')]
import convert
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


if __name__ == '__main__':
    unittest.main()
