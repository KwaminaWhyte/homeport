#!/usr/bin/env python3
"""FreeArc archives with the step "lz4", and with each checksum that Homeport knows. They are made here and opened with the farc in Homeport's
app (HOMEPORT_PEEL_TOOLS, or build/Homeport.app), else the test is skipped."""
import os, struct, subprocess, sys, tempfile, unittest
from unittest import mock

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
sys.path[:0] = [os.path.join(ROOT, 'app'), os.path.dirname(os.path.abspath(__file__))]
import peel_formats as formats
from test_prec import freearc

FARC = os.path.join(os.environ.get('HOMEPORT_PEEL_TOOLS') or os.path.join(ROOT, 'build/Homeport.app/Contents/Resources/parts/tools'), 'farc')
PLAIN = b'abcabcabcabc!' + b'a' * 300 + b'the end'
# Three letters and a copy of 9 from 3 back; "!a" and a copy of 299 from 1 back; seven letters.
PACKED = b'\x35abc\x03\0' + b'\x2f!a\x01\0\xff\x19' + b'\x70the end'


def blocks(*parts):
    """What the step 4x4 writes: the size of each part, or -1 for one that is not packed."""
    return struct.pack('<I', 0) + b''.join(struct.pack('<iI', size, len(data)) + data for size, data in parts)


@unittest.skipUnless(os.path.exists(FARC), 'Homeport is not built here')
class Lz4(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.base = folder.name

    def opened(self, packed, plain, poly='ieee', told=None):
        name = os.path.join(self.base, 'data.arc')
        with mock.patch('zlib.crc32', lambda data: formats._crc32_reflected(data, formats.FREARC_CRC_POLYS[poly])):
            data = freearc('level.dat', '4x4:lz4', packed, plain)
        with open(name, 'wb') as f:
            f.write(data)
        self.assertEqual(formats.freearc_crc_poly(name), poly)
        r = subprocess.run([FARC, '--crc-poly', hex(formats.FREARC_CRC_POLYS[told or poly]), 'extract', '--verify-crc', '--overwrite', 'always', '-o', self.base, '--', name],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if r.returncode:
            return r.stdout.decode('utf-8', 'replace')
        with open(os.path.join(self.base, 'level.dat'), 'rb') as f:
            return f.read()

    def test_every_checksum(self):
        for poly in formats.FREARC_CRC_POLYS:
            self.assertEqual(self.opened(blocks((len(PLAIN), b'\x01' + PACKED), (-1, b'as it was')), PLAIN + b'as it was', poly), PLAIN + b'as it was')
        self.assertIn('CRC-32 mismatch', self.opened(blocks((-1, PLAIN)), PLAIN, 'of-2016', 'ieee'))

    def test_damaged_blocks_are_refused(self):
        for wrong in (b'\x01' + PACKED[:-1], b'\x02' + PACKED, b'\x01\x35abc\x04\0' + PACKED[6:], b''):
            self.assertIsInstance(self.opened(blocks((len(PLAIN), wrong)), PLAIN), str)
        self.assertIsInstance(self.opened(blocks((len(PLAIN) - 1, b'\x01' + PACKED)), PLAIN), str)


if __name__ == '__main__':
    unittest.main()
