#!/usr/bin/env python3
"""Where the converter gives up: a program whose bytes are no code, and one that is too large for the Mac's memory."""
import os, sys, tempfile, time, unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', '..', 'convert'), os.path.join(HERE, '..', '..', 'convert', 'translate')]
import limits
from test_converter import RET, convert_main, text_functions, write_fixture


def endless(path):
    """Makes the program's first part 16 MB long, of which its file has the first 512 bytes: the rest is zeros, which can be read as code."""
    with open(path, 'r+b') as f:
        data = bytearray(f.read())
        at = int.from_bytes(data[0x3c:0x40], 'little')
        table = at + 24 + int.from_bytes(data[at + 20:at + 22], 'little')
        room, two = 16 << 20, 0x1000 + (16 << 20)
        data[table + 8:table + 12] = room.to_bytes(4, 'little')
        data[table + 40 + 12:table + 40 + 16] = two.to_bytes(4, 'little')
        data[at + 24 + 56:at + 24 + 60] = (two + 0x1000).to_bytes(4, 'little')
        f.seek(0)
        f.write(data)
    return path


class Limits(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name

    def refused(self, exe, *options):
        with self.assertRaises(SystemExit) as why:
            convert_main(exe, os.path.join(self.folder, 'code'), *options)
        return str(why.exception)

    def test_code_without_end(self):
        exe = endless(write_fixture(self.folder, 'game.exe', dll=False, imagebase=0x400000, code=b'\x90' * 0x200))
        before = time.monotonic()
        self.assertEqual(self.refused(exe), f'{exe}: {limits.NOT_CODE}')
        self.assertLess(time.monotonic() - before, 30)

    def test_a_dll_of_that_kind_is_left_out(self):
        exe = write_fixture(self.folder, 'game.exe', dll=False, imagebase=0x400000)
        path = endless(write_fixture(self.folder, 'noise.dll', code=b'\x90' * 0x200))
        self.assertIn('left out: noise.dll: ' + limits.NOT_CODE, convert_main(exe, os.path.join(self.folder, 'code'), '--module', path))

    def test_memory(self):
        limits.look('game.exe', 10, 10, lambda: 74, 100)
        with self.assertRaises(SystemExit) as why:
            limits.look('game.exe', 10, 10, lambda: 76, 100)
        self.assertIn('too large', str(why.exception))
        self.assertGreater(limits.memory(), 1 << 20)


if __name__ == '__main__':
    unittest.main()
