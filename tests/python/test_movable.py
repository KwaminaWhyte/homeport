#!/usr/bin/env python3
"""Which functions do the same wherever their bytes lie, so that a program's own copy of one can run what was converted."""
import os, sys, tempfile, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert', 'translate'), os.path.join(ROOT, 'tests', 'python')]
import convert
import movable
from test_converter import minimal_pe

START = 0x401000
LONG = '0f58c1' * 10 + '83c001 '  # addps xmm0, xmm1, ten times; add eax, 1
MOVABLE = {
    'a loop': (LONG + '49 75fd c3', [[0, 37]]),                               # dec ecx; jne back to it
    'data at a fixed address': (LONG + '0f590500204000 c3', [[0, 41]]),       # mulps xmm0, [0x402000]
    'a call through a register, as a jump': (LONG + 'ffe0', [[0, 35]]),       # jmp eax: where it goes does not depend on the place
    'a piece behind a hole': (LONG + 'eb03 cccccc 40 c3', [[0, 35], [38, 2]]),  # jmp over three bytes
}
OTHERS = {
    'a call by distance': LONG + 'e800000000 58 c3',       # call; pop eax: asks where it lies
    'a call through a register': LONG + 'ffd0 c3',         # its return address is another in the copy
    'a jump out of it': LONG + 'e900100000',
    'a branch out of it': LONG + '7480 c3',
    'something that is not translated': LONG + 'f4 c3',    # hlt
    'a short one': '83c001 c3',
}


class Movable(unittest.TestCase):
    def ranges(self, code):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, 'program.exe')
            with open(path, 'wb') as f: f.write(minimal_pe(code=bytes.fromhex(code).ljust(0x200, b'\xcc')))
            p = convert.Program(path)
            p.find([])
            self.assertIn(START, p.functions)
            return p, movable.ranges(p, START)

    def test_movable(self):
        for what, (code, pieces) in MOVABLE.items():
            with self.subTest(what): self.assertEqual(self.ranges(code)[1], pieces)

    def test_a_pointer_into_it_makes_two_of_it(self):
        code = '55' + LONG + '49 75fd 5d c3'                                  # push ebp; ...; pop ebp; ret
        for more, whole in ('', True), ('e800000000', False):                 # with a call in the second half it depends on its place again
            with self.subTest(more):
                p, found = self.ranges(code + ' cccccc b801104000 c3' if not more else '55' + LONG + more + ' 5d c3')
                p.find([START + 1])
                self.assertIn(START + 1, p.functions)
                self.assertEqual(len(p.functions[START]), 1)
                self.assertEqual(movable.ranges(p, START), [[0, 39]] if whole else None)
                self.assertEqual(movable.ranges(p, START + 1), [[0, 38]] if whole else None)

    def test_not_movable(self):
        for what, code in OTHERS.items():
            with self.subTest(what): self.assertIsNone(self.ranges(code)[1])

    def test_table(self):
        p, _ = self.ranges(MOVABLE['a piece behind a hole'][0])
        self.assertIn('0x401000u, 2u, 0x0u, 0x23u, 0x26u, 0x2u,', movable.table([p]))


if __name__ == '__main__':
    unittest.main()
