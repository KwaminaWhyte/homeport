#!/usr/bin/env python3
"""app/peel_patch.py: a file and the difference beside it become the file that the game needs. The differences are made here."""
import os, random, sys, tempfile, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'app'), os.path.dirname(os.path.abspath(__file__))]
import peel_patch


def number(value, other=0, bits=0):
    """In groups of seven bits, the highest first; `other` takes the first `bits` bits."""
    groups = [value & 127]
    while value >> 7:
        value >>= 7
        groups.append(value & 127)
    if groups[-1] >> (7 - bits):
        groups.append(0)
    groups.reverse()
    groups[0] |= other << (8 - bits)
    for i in range(len(groups) - 1):
        groups[i] |= 0x80 >> (bits if i == 0 else 0)
    return bytes(groups)


def difference(old, covers, new, added, size=None, packed=0, count=None, was=None):
    """covers: [(place in the old file, how many fresh bytes before it, how much is copied)], new: the fresh bytes,
    added: [(how many bytes, kind 0 to 3, their codes)]"""
    places, back = b'', 0
    for at, fresh, copied in covers:
        places += number(abs(at - back), at < back, 1) + number(fresh) + number(copied)
        back = at + copied
    control = b''.join(number(n - 1, kind, 2) for n, kind, _ in added)
    codes = b''.join(c for _, _, c in added)
    size = len(new) + sum(c[2] for c in covers) if size is None else size
    numbers = [size, len(old) if was is None else was, len(covers) if count is None else count, len(places), packed, len(control), 0, len(codes), 0, len(new), 0]
    return b'HDIFF13&\0' + b''.join(map(number, numbers)) + places + control + codes + new


class Patch(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = temp.name

    def put(self, name, data):
        path = os.path.join(self.base, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(data)
        return path

    def apply(self, old, diff):
        to = os.path.join(self.base, 'new')
        peel_patch.apply(self.put('a.pack', old), self.put('a.pack.x5', diff), to)
        with open(to, 'rb') as f:
            return f.read()

    def test_numbers(self):
        for value in (0, 1, 31, 32, 63, 64, 127, 128, 300, 1 << 20, 468168066, 1 << 40):
            for bits in (0, 1, 2):
                for other in range(1 << bits):
                    data = number(value, other, bits)
                    reader = peel_patch.Numbers(data, 0, len(data))
                    self.assertEqual((reader.next(bits), reader.at), ((other, value), len(data)))
        self.assertEqual(number(468168066).hex(), '81df9edb02')     # as it stands in a real file

    def test_copies_and_fresh_bytes(self):
        old, new = b'0123456789abcdef', b'NEWS'
        made = difference(old, [(10, 1, 3), (2, 2, 4), (6, 0, 2)], new, [(13, 0, b'')])
        self.assertEqual(self.apply(old, made), b'Nabc' + b'EW2345' + b'67' + b'S')
        self.assertEqual(self.apply(old, difference(old, [], b'all new', [(7, 0, b'')])), b'all new')

    def test_what_is_added_to_the_bytes(self):
        old = bytes(range(100, 120))
        made = difference(old, [(0, 0, 20)], b'\xff', [(3, 0, b''), (4, 1, b''), (5, 2, b'\x02'), (4, 3, b'\x01\x02\x03\xff'), (5, 0, b'')])
        self.assertEqual(self.apply(old, made), bytes([100, 101, 102, 102, 103, 104, 105, 109, 110, 111, 112, 113, 113, 115, 117, 114, 116, 117, 118, 119, 255]))

    def test_any_pair(self):
        luck = random.Random(5)
        for _ in range(40):
            old = luck.randbytes(luck.randrange(1, 3000))
            covers, new, whole = [], b'', b''
            for _ in range(luck.randrange(30)):
                at = luck.randrange(len(old)); fresh, copied = luck.randbytes(luck.randrange(200)), luck.randrange(len(old) - at + 1)
                covers.append((at, len(fresh), copied)); new += fresh; whole += fresh + old[at:at + copied]
            end = luck.randbytes(luck.randrange(1, 90)); new += end; whole += end
            added, left, change = [], len(whole), b''
            while left:
                n, kind = luck.randrange(1, left + 1), luck.randrange(4)
                codes = {0: b'', 1: b'', 2: luck.randbytes(1), 3: luck.randbytes(n)}[kind]
                change += {0: bytes(n), 1: b'\xff' * n, 2: codes * n, 3: codes}[kind]
                added.append((n, kind, codes)); left -= n
            self.assertEqual(self.apply(old, difference(old, covers, new, added)), bytes((a + b) & 255 for a, b in zip(whole, change)))

    def test_what_does_not_fit_is_refused(self):
        old = b'0123456789'
        good = difference(old, [(2, 1, 4)], b'ab', [(6, 0, b'')])
        self.assertEqual(self.apply(old, good), b'a2345b')
        bad = [difference(old, [(2, 1, 9)], b'ab', [(11, 0, b'')]),                     # copies from behind the end
               difference(old, [(2, 3, 4)], b'ab', [(6, 0, b'')], size=6),              # asks for more fresh bytes than there are
               difference(old, [(2, 1, 4)], b'ab', [(6, 0, b'')], size=5), difference(old, [(2, 1, 4)], b'ab', [(6, 0, b'')], size=9), difference(old, [(2, 1, 4)], b'ab', [(6, 0, b'')], size=1 << 40),
               difference(old, [(2, 1, 4)], b'ab', [(3, 0, b'')]), difference(old, [(2, 1, 4)], b'ab', [(6, 3, b'x')]),
               difference(old, [(2, 1, 4)], b'ab', [(6, 0, b'')], count=2), difference(old, [(2, 1, 4)], b'ab', [(6, 0, b'')], was=11), difference(old, [(2, 1, 4)], b'ab', [(6, 0, b'')], packed=3),
               good[:-1], good + b'x', good[:20], b'HDIFF13&zlib\0' + good[9:], b'HDIFF13&\0' + b'\xff' * 60, b'']
        for i, diff in enumerate(bad):
            with self.subTest(i), self.assertRaises(peel_patch.PatchError):
                self.apply(old, diff)
        # A negative place: the first step goes back before the beginning.
        places = number(3, 1, 1) + number(0) + number(2)
        with self.assertRaises(peel_patch.PatchError):
            self.apply(old, b'HDIFF13&\0' + b''.join(map(number, [2, 10, 1, len(places), 0, 1, 0, 0, 0, 0, 0])) + places + number(1, 0, 2))

    def test_damaged_bytes_never_do_more_than_fail(self):
        old = bytes(range(256)) * 4
        good, luck = difference(old, [(5, 2, 300), (90, 1, 500)], b'wxyz', [(400, 0, b''), (404, 2, b'\x05')]), random.Random(1)
        for _ in range(600):
            diff = bytearray(good)
            diff[luck.randrange(9, len(diff))] = luck.randrange(256)
            try:
                self.assertLess(len(self.apply(old, bytes(diff))), peel_patch.MOST)
            except peel_patch.PatchError:
                pass

    def test_which_files_belong_together(self):
        old = b'0123456789'
        good = difference(old, [(2, 1, 4)], b'ab', [(6, 0, b'')])
        self.put('g/in.pack', old), self.put('g/in.pack.x5', good), self.put('g/b/c', old), self.put('g/b/c.hdiff', good)
        self.put('g/other', b'of another size'), self.put('g/other.x5', good), self.put('g/alone.x5', good), self.put('g/text', old), self.put('g/text.bak', old)
        self.assertEqual(sorted((os.path.relpath(a, self.base), os.path.relpath(b, self.base), n) for a, b, n in peel_patch.pairs(os.path.join(self.base, 'g'))),
                         [('g/b/c', 'g/b/c.hdiff', 6), ('g/in.pack', 'g/in.pack.x5', 6)])


if __name__ == '__main__':
    unittest.main()
