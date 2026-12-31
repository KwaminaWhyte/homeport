#!/usr/bin/env python3
"""FreeArc archives with the steps "prec" and "srep", as in some repacks: what comes out must be the very bytes that went in. The archives are
made here and opened with the unarc in Homeport's app (HOMEPORT_PEEL_TOOLS, or build/Homeport.app), else the test is skipped."""
import hashlib, os, random, struct, subprocess, sys, tempfile, unittest, zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
UNARC = os.path.join(os.environ.get('HOMEPORT_PEEL_TOOLS') or os.path.join(ROOT, 'build/Homeport.app/Contents/Resources/parts/tools'), 'unarc')


def number(value):
    size = next(n for n in range(1, 9) if value < 1 << 7 * n)
    return (value << size | (1 << size - 1) - 1).to_bytes(size, 'little')


def freearc(name, method, packed, plain):
    """An archive of FreeArc 0.67 with one file: a header, the packed file, a list of files and an end, each of these three with its description."""
    out, parts = b'', []

    def control(kind, data):
        nonlocal out
        at, out = len(out), out + data
        words = struct.pack('<I', 0x01437241) + number(kind) + b'storing\0' + number(len(data)) + number(len(data)) + struct.pack('<I', zlib.crc32(data))
        out += words + struct.pack('<I', zlib.crc32(words))
        parts.append((kind, at, data))
    control(1, b'ArC\x01\x07\x06\0\0')
    at, out = len(out), out + packed
    control(3, number(1) + number(1) + method.encode() + b'\0' + number(len(out) - at) + number(len(packed)) + number(1) + b'\0' + name.encode() + b'\0'
            + number(0) + number(len(plain)) + struct.pack('<I', 1000000000) + b'\0' + struct.pack('<I', zlib.crc32(plain)) + b'\0')
    end = number(len(parts))
    for kind, at, data in parts:
        end += number(kind) + b'storing\0' + number(len(out) - at) + number(len(data)) * 2 + struct.pack('<I', zlib.crc32(data))
    control(4, end + b'\0' + number(0) + b'\0' + number(0))
    return out


def raw(data):
    return b'\0' + struct.pack('>Q', len(data)) + data


def packed(plain, level=9, window=15, memory=8, fixes=(), within=None, cut=0):
    """(the zlib stream as it lay in the game without its checksum, the part that stands for it)."""
    head = (window - 8 << 4 | 8) << 8 | (level > 6) * 0xc0
    head += -head % 31
    pack = zlib.compressobj(level, zlib.DEFLATED, -max(window, 9), memory)
    stream = bytearray(pack.compress(plain) + pack.flush())
    if cut:
        del stream[-cut:]
    for at, byte in fixes:
        stream[at] = byte
    part = bytes([1 | bool(fixes) << 1 | level << 2 | (within is not None) << 7, 255, window - 8 << 4 | memory]) + struct.pack('>H', head + 1)
    if fixes:
        part += struct.pack('>I', 5 * len(fixes)) + b''.join(struct.pack('>IB', at, byte) for at, byte in fixes)
    part += struct.pack('>II', len(stream), len(plain)) + (struct.pack('>Q', len(within)) + within if within is not None else plain)
    return struct.pack('>H', head) + bytes(stream), part


def srep(data, before=b''):
    """A stream in which nothing repeats, of version 3 with an MD5 for each block."""
    return before + b'\x17\x18\x35\x26SREP' + bytes([3, 0, 0, 0]) + struct.pack('<I', 512) + struct.pack('<III', len(data), len(data), 0) + hashlib.md5(data).digest() + data


HEAD = b'PCF\0\x04\x02\0$$arcdatafile$$.tmp\0'


@unittest.skipUnless(os.path.exists(UNARC), 'Homeport is not built here')
class Prec(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.base = folder.name

    def opened(self, method, packed, plain):
        with open(os.path.join(self.base, 'data.arc'), 'wb') as f:
            f.write(freearc('level.dat', method, packed, plain))
        r = subprocess.run([UNARC, 'x', '-o+', '--noarcext', '-dp' + self.base, '--', os.path.join(self.base, 'data.arc')], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if r.returncode:
            return r.stdout.decode('utf-8', 'replace')
        with open(os.path.join(self.base, 'level.dat'), 'rb') as f:
            return f.read()

    def test_streams_are_made_again_byte_for_byte(self):
        dice = random.Random(5)
        text = b''.join(b'%d %s\n' % (n, dice.choice((b'wall', b'door', b'floor'))) * dice.randint(1, 4) for n in range(60000))      # larger than one step
        game, stream = b'start', raw(b'start')
        for plain, how in ((text, {}), (text[:5000], dict(level=6, memory=2)), (text[:90000], dict(level=1, window=13)), (b'', {}), (text[:300], dict(level=8, window=8, memory=4)),
                           (text[:70000], dict(fixes=((0, 7), (1, 9), (4000, 1)))), (text[:3000], dict(cut=3))):
            was, part = packed(plain, **how)
            game, stream = game + was + b'between', stream + part + raw(b'between')
        inner, part = packed(b'a picture ' * 50, level=7)
        outer, whole = packed(b'x' + inner + b'y', within=raw(b'x') + part + raw(b'y'))
        game, stream = game + outer, stream + whole
        self.assertEqual(self.opened('prec', HEAD + stream, game), game)

    def test_what_is_wrong_is_refused(self):
        was, part = packed(b'level one ' * 40)
        good = HEAD + part
        self.assertEqual(self.opened('prec', good, was), was)
        for name, data in (('cut off', good[:-5]), ('another version', good.replace(b'\0\x04\x02', b'\0\x04\x06', 1)), ('a picture', HEAD + b'\x01\x05' + part[2:]), ('no name', b'PCF\0\x04\x02\0' + b'x' * 5000),
                           ('a length', HEAD + b'\0' + b'\xff' * 8), ('level 0', HEAD + b'\x01' + part[1:]), ('a flag', HEAD + bytes([part[0] | 64]) + part[1:])):
            said = self.opened('prec', data, was)
            self.assertIsInstance(said, str, name)
            self.assertIn('ERROR', said, name)

    def test_srep_as_a_program_of_its_own(self):
        data = b'level one ' * 40
        for before in (b'', b'\x01'):
            self.assertEqual(self.opened('srep:m2f', srep(data, before), data), data)
        was, part = packed(data)
        self.assertEqual(self.opened('prec+srep:m2f', srep(HEAD + part, b'\x01'), was), was)


if __name__ == '__main__':
    unittest.main()
