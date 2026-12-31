#!/usr/bin/env python3
"""A locked RAR archive opens with the password that lies beside it, and with no other. The archive is made here; the tools that open it are
the ones in Homeport's app (HOMEPORT_PEEL_TOOLS, or build/Homeport.app), else the test is skipped."""
import hashlib, os, struct, subprocess, sys, tempfile, unittest, zlib

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
sys.path.insert(0, os.path.join(ROOT, 'app'))
import peel
import peel_fixtures as fix

TOOLS = os.environ.get('HOMEPORT_PEEL_TOOLS') or os.path.join(ROOT, 'build/Homeport.app/Contents/Resources/parts/tools')


def number(value):
    out = b''
    while value > 127:
        out, value = out + bytes([value & 127 | 128]), value >> 7
    return out + bytes([value])


def block(kind, flags, body, extra=b'', size=None):
    inside = number(kind) + number(flags) + (number(len(extra)) if flags & 1 else b'') + (number(size) if flags & 2 else b'') + body + extra
    whole = number(len(inside)) + inside
    return struct.pack('<I', zlib.crc32(whole)) + whole


def locked_rar(files, password):
    """RAR 5 as its author documents it (rarlab.com/technote.htm): files stored, each locked with AES-256, their names readable."""
    out = b'Rar!\x1a\x07\x01\x00' + block(1, 0, number(0))
    for n, (name, data) in enumerate(files.items()):
        salt, start, rounds = bytes([n + 1] * 16), bytes([n + 101] * 16), 10
        derive = lambda more: hashlib.pbkdf2_hmac('sha256', password.encode(), salt, (1 << rounds) + more)
        folded = bytearray(8)
        for i, byte in enumerate(derive(32)):
            folded[i % 8] ^= byte
        check = bytes(folded) + hashlib.sha256(folded).digest()[:4]
        stored = subprocess.run(['/usr/bin/openssl', 'enc', '-aes-256-cbc', '-nopad', '-K', derive(0).hex(), '-iv', start.hex()], input=data + b'\0' * (-len(data) % 16), stdout=subprocess.PIPE, check=True).stdout
        record = number(1) + number(0) + number(1) + bytes([rounds]) + salt + start + check
        words = name.encode()
        out += block(2, 3, number(4) + number(len(data)) + number(0o100644) + struct.pack('<I', zlib.crc32(data)) + number(0) + number(1) + number(len(words)) + words, number(len(record)) + record, len(stored)) + stored
    return out + block(5, 0, number(0))


@unittest.skipUnless(os.path.exists(os.path.join(TOOLS, 'unar')) and os.path.exists('/usr/bin/openssl'), 'Homeport is not built here')
class Locked(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        was = os.environ.get('HOMEPORT_PEEL_TOOLS')
        self.addCleanup(lambda: os.environ.pop('HOMEPORT_PEEL_TOOLS') if was is None else os.environ.__setitem__('HOMEPORT_PEEL_TOOLS', was))
        os.environ['HOMEPORT_PEEL_TOOLS'] = TOOLS
        self.base = os.path.realpath(folder.name)
        self.game = fix.program(9000)
        os.makedirs(os.path.join(self.base, 'pack'))
        with open(os.path.join(self.base, 'pack/game.rar'), 'wb') as f:
            f.write(locked_rar({'Game/Game.exe': self.game, 'Game/data/level.dat': b'level one'}, 'open sesame'))

    def peel(self, password):
        note = os.path.join(self.base, 'pack/Password.txt')
        if password:
            with open(note, 'w') as f:
                f.write(password)
        return peel.Peeler(os.path.join(self.base, 'work')).peel(os.path.join(self.base, 'pack'))

    def test_the_right_password(self):
        loose = self.peel('open sesame')
        with open(os.path.join(loose, 'Game/Game.exe'), 'rb') as a, open(os.path.join(loose, 'Game/data/level.dat'), 'rb') as b:
            self.assertEqual((a.read(), b.read()), (self.game, b'level one'))

    def test_a_wrong_one_and_none(self):
        for password, words in (('open barley', 'is not the right one'), (None, 'does not know')):
            if password is None:
                os.remove(os.path.join(self.base, 'pack/Password.txt'))
            os.makedirs(os.path.join(self.base, 'work'), exist_ok=True)
            with self.assertRaises(peel.Stop) as stop:
                self.peel(password)
            self.assertIn(words, str(stop.exception))
            self.assertNotIn('barley', str(stop.exception) + stop.exception.detail)
            subprocess.run(['/bin/rm', '-r', os.path.join(self.base, 'work')], check=True)


if __name__ == '__main__':
    unittest.main()
