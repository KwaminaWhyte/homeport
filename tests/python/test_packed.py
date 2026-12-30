#!/usr/bin/env python3
"""A program that unpacks itself while it runs is refused at once, whatever its packer calls the parts. And how a program lies in memory."""
import os
import random
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pefile
from test_converter import convert, minimal_pe
import packed


class Packed(unittest.TestCase):
    def test_code_that_looks_like_noise(self):
        noise = random.Random(1).randbytes(0x4000)
        for names in (('.text', '.rdata'), ('kkrunchy', '.rdata'), ('', '')):  # some packers name their parts, some do not
            with self.subTest(names), tempfile.TemporaryDirectory() as folder:
                path = os.path.join(folder, 'packed.exe')
                with open(path, 'wb') as f:
                    f.write(minimal_pe(section_names=names, code=noise))
                with self.assertRaises(SystemExit) as caught:
                    convert.Program(path)
                self.assertIn('packed or encrypted', str(caught.exception))

    def test_code_hidden_among_the_resources(self):
        noise, plain, runs = random.Random(2).randbytes(0x4000), bytes(range(64)) * 0x100, 0x60000020
        for name, data, flags, holds_resources, wanted in (
                (b'.rsrc', noise, runs, False, True), (b'.rsrc', noise, runs, True, False),     # real resources, such as pictures, may look like noise
                (b'.rsrc', noise, 0x40000040, False, False), (b'.rsrc', plain, runs, False, False), (b'.data', noise, runs, False, False)):
            with self.subTest(name=name, flags=flags, holds_resources=holds_resources):
                pe = pefile.PE(data=minimal_pe(), fast_load=True)
                part = pe.sections[1]
                part.Name, part.Characteristics, part.SizeOfRawData, part.get_data = name, flags, len(data), lambda data=data: data
                pe.OPTIONAL_HEADER.DATA_DIRECTORY[2].VirtualAddress = part.VirtualAddress if holds_resources else 0
                self.assertEqual(packed.is_packed(pe), wanted)

    def test_the_program_as_it_lies_in_memory(self):
        pe = pefile.PE(data=minimal_pe(code=bytes(range(256)) * 7), fast_load=True)
        for size in pe.OPTIONAL_HEADER.SizeOfImage, pe.OPTIONAL_HEADER.SizeOfImage + 0x3000, 0:
            pe.OPTIONAL_HEADER.SizeOfImage = size
            for _ in range(2):  # it leaves the header as it was
                self.assertEqual(packed.mapped(pe), pe.get_memory_mapped_image().ljust(size, b'\0'))


if __name__ == '__main__':
    unittest.main()
