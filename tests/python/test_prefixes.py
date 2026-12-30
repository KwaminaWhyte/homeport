#!/usr/bin/env python3
"""Jumps, calls and returns with `bnd` or `notrack` before them are plain ones, in 32-bit and in 64-bit programs."""
import os, sys, tempfile, unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', '..', 'convert'), os.path.join(HERE, '..', '..', 'convert', 'translate')]
import capstone
import convert, program64
from test_converter import convert_main, text_functions, write_fixture


class Prefixes(unittest.TestCase):
    """Each is translated like the one without it, only longer."""
    branches = ['75 05', '0f 85 05 00 00 00', '7f f0', 'e9 05 00 00 00', 'eb 05', 'ff e0', 'ff 10', 'ff 63 08', 'e8 05 00 00 00', 'c3', 'c2 08 00', 'e3 05']

    def check(self, p):
        for code in self.branches:
            for prefix, only in (('f2', None), ('3e', 'ff'), ('f2 3e', 'ff')):
                if only and not code.startswith(only):
                    continue
                with self.subTest(code=code, prefix=prefix):
                    plain, longer = bytes.fromhex(code), bytes.fromhex(prefix + code)
                    a = p.translate(next(p.md.disasm(plain, 0x401100 + len(longer) - len(plain), 1)))
                    b = p.translate(next(p.md.disasm(longer, 0x401100, 1)))
                    self.assertIsNone(b.problem)
                    for part in ('after', 'kind', 'text', 'jumps', 'call', 'quiet'):
                        self.assertEqual(getattr(a, part), getattr(b, part), part)

    def test_32_bit(self):
        with tempfile.TemporaryDirectory() as folder:
            self.check(convert.Program(write_fixture(folder, 'game.exe', dll=False, imagebase=0x400000)))

    def test_64_bit(self):
        p = program64.Program64.__new__(program64.Program64)
        p.md, p.imports, p.relocated, p.code, p.base = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64), {}, set(), [], 0x140000000
        p.md.detail = True
        self.check(p)

    def test_a_whole_function(self):
        """dec eax; bnd jne back; bnd call the next; bnd ret"""
        with tempfile.TemporaryDirectory() as folder:
            code = text_functions(bytes.fromhex('48 f2 75 fc f2 e8 06 00 00 00 f2 c3'), b'\x33\xc0\xf2\xc3')
            exe = write_fixture(folder, 'game.exe', dll=False, imagebase=0x400000, code=code)
            said = convert_main(exe, os.path.join(folder, 'code'))
            self.assertIn('2 functions', said)
            self.assertIn(' 0 instructions not translated', said)


if __name__ == '__main__':
    unittest.main()
