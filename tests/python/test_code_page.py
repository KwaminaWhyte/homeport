#!/usr/bin/env python3
"""Which 8-bit code page a program is made for: from the recipe, its version resource, or the language of all its resources."""
import os, struct, sys, tempfile, unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', '..', 'convert'), os.path.join(HERE, '..', '..', 'convert', 'translate')]
import pefile
from code_page import CodePage
from test_converter import convert_main, write_fixture

ICON, STRINGS, VERSION = 3, 6, 16


def version(*pairs):
    """VS_VERSIONINFO, only as far as the languages."""
    def block(key, value=b'', inside=b''):
        head = key.encode('utf-16-le') + b'\0\0'
        head += b'\0' * (-(6 + len(head)) % 4) + value
        head += b'\0' * (-len(head) % 4 + 2) if inside else b''
        return struct.pack('<HHH', 6 + len(head) + len(inside), len(value), 0) + head + inside
    return block('VS_VERSION_INFO', bytes(52), block('VarFileInfo', b'', block('Translation', b''.join(struct.pack('<HH', *p) for p in pairs))))


def resources(place, *entries):
    """A resource section at the address `place`: (kind, language, data) each."""
    parts, data, size = [], b'', 16 + 8 * len(entries) + len(entries) * (24 + 24 + 16)
    root = struct.pack('<IIHHHH', 0, 0, 0, 0, 0, len(entries))
    for i, (kind, language, content) in enumerate(entries):
        name = 16 + 8 * len(entries) + i * 64
        root += struct.pack('<II', kind, name | 1 << 31)
        parts.append(struct.pack('<IIHHHH', 0, 0, 0, 0, 0, 1) + struct.pack('<II', 1, name + 24 | 1 << 31)
                     + struct.pack('<IIHHHH', 0, 0, 0, 0, 0, 1) + struct.pack('<II', language, name + 48)
                     + struct.pack('<IIII', place + size + len(data), len(content), 0, 0))
        data += content + b'\0' * (-len(content) % 4)
    return root + b''.join(parts) + data


class Pages(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name

    def program(self, *entries):
        path = write_fixture(self.folder, 'game.exe', dll=False, imagebase=0x400000)
        if not entries:
            return path
        with open(path, 'rb') as f:
            data = bytearray(f.read())
        at = struct.unpack_from('<I', data, 0x3c)[0]
        table = at + 24 + struct.unpack_from('<H', data, at + 20)[0]
        place = struct.unpack_from('<I', data, at + 24 + 56)[0]
        new = resources(place, *entries)
        new += b'\0' * (-len(new) % 0x1000)
        data[table + 80:table + 120] = struct.pack('<8sIIIIIIHHI', b'.rsrc', len(new), place, len(new), len(data), 0, 0, 0, 0, 0x40000040)
        struct.pack_into('<H', data, at + 6, 3)
        struct.pack_into('<I', data, at + 24 + 56, place + len(new))
        struct.pack_into('<II', data, at + 24 + 96 + 16, place, len(new))
        with open(path, 'wb') as f:
            f.write(data + new)
        return path

    def page(self, *entries, asked=None):
        return CodePage(pefile.PE(self.program(*entries), fast_load=True), asked).number

    def test_version_resource(self):
        self.assertEqual(self.page((VERSION, 0x411, version((0x411, 932)))), 932)
        self.assertEqual(self.page((VERSION, 0, version((0x411, 0x4b0)))), 932)     # the text of the resource itself is in Unicode
        self.assertEqual(self.page((VERSION, 0, version((0x419, 1251)))), 1251)
        self.assertEqual(self.page((VERSION, 0, version((0x404, 950)))), 950)
        self.assertEqual(self.page((VERSION, 0, version((0x804, 936)))), 936)
        self.assertEqual(self.page((VERSION, 0, version((0x415, 1250)))), 1250)
        self.assertEqual(self.page((VERSION, 0, version((0, 932)))), 932)           # a neutral language, and yet a page
        self.assertEqual(self.page((VERSION, 0, version((0x409, 1252)))), 1252)

    def test_version_resource_goes_before_the_others(self):
        self.assertEqual(self.page((VERSION, 0x409, version((0x411, 932))), (ICON, 0x409, b'icon')), 932)
        self.assertEqual(self.page((VERSION, 0x411, version((0x409, 1252))), (ICON, 0x411, b'icon')), 1252)

    def test_language_of_all_resources(self):
        self.assertEqual(self.page((ICON, 0x411, b'icon'), (STRINGS, 0x411, b'text')), 932)
        self.assertEqual(self.page((ICON, 0x407, b'icon')), 1252)

    def test_no_guess(self):
        self.assertEqual(self.page(), 1252)
        self.assertEqual(self.page((ICON, 0, b'icon'), (STRINGS, 0x411, b'text')), 1252)        # neutral beside another
        self.assertEqual(self.page((ICON, 0x409, b'icon'), (STRINGS, 0x411, b'text')), 1252)    # English beside another
        self.assertEqual(self.page((ICON, 0, b'icon')), 1252)
        self.assertEqual(self.page((VERSION, 0, version((0x409, 1252), (0x411, 932)))), 1252)   # made for two
        self.assertEqual(self.page((VERSION, 0, b'nothing of the kind')), 1252)

    def test_recipe(self):
        self.assertEqual(self.page((VERSION, 0, version((0x411, 932))), asked=1251), 1251)
        self.assertEqual(self.page((VERSION, 0, version((0x411, 932))), asked=1252), 1252)

    def test_converter(self):
        for entries, options, line, why in (
                ([(VERSION, 0, version((0x411, 932)))], [], 'const unsigned kit_code_page = 932;', 'code page 932: by its version resource: language 0411'),
                ([(VERSION, 0, version((0x411, 932)))], ['--code-page', '1252'], None, 'code page 1252: as the recipe says'),
                ([], [], None, 'code page 1252: ')):
            out = os.path.join(self.folder, 'code')
            said = convert_main(self.program(*entries), out, *options)
            with open(os.path.join(out, 'program.c')) as f:
                code = f.read()
            self.assertEqual(line in code if line else 'kit_code_page' not in code, True)
            self.assertIn(why, said)


if __name__ == '__main__':
    unittest.main()
