#!/usr/bin/env python3
"""Microsoft's libraries out of their free package, with small stand-ins for the package and the tool. Nothing is run."""
import os, struct, sys, tempfile, unittest, zipfile
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', 'app')]
import peel_fixtures as fixtures
import runtimes


def dll(name, version=(9, 0), machine=0x14c):
    """A DLL that calls itself `name`, with a version block."""
    head = bytearray(0x200)
    head[:2] = b'MZ'
    struct.pack_into('<I', head, 0x3c, 0x40)
    head[0x40:0x44] = b'PE\0\0'
    struct.pack_into('<HHIIIHH', head, 0x44, machine, 1, 0, 0, 0, 224, 0x2102)
    struct.pack_into('<I', head, 0x40 + 24 + (112 if machine == 0x8664 else 96), 0x1000)
    struct.pack_into('<4I', head, 0x40 + 24 + 224 + 8, 0x100, 0x1000, 0x100, 0x200)
    exports = bytearray(0x100)
    struct.pack_into('<I', exports, 12, 0x1040)
    exports[0x40:0x40 + len(name) + 1] = name.encode() + b'\0'
    return bytes(head + exports) + b'\xbd\x04\xef\xfe' + b'\0' * 4 + struct.pack('<2I', *version)


class Runtimes(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.base = os.path.realpath(folder.name)
        self.game, self.work = os.path.join(self.base, 'copy', 'Game'), os.path.join(self.base, 'work')
        os.makedirs(self.game), os.makedirs(self.work)
        tools = fixtures.stand_ins(os.path.join(self.base, 'tools'), {
            'vcredist_x86.exe': {'tool': '7z', 'files': {'vc_red.cab': b'MSCF', 'readme.txt': b'hello'}},
            'vc_red.cab': {'tool': '7z', 'files': {
                'nosxs_msvcr90.dll': dll('MSVCR90.dll', (9, 1)), 'msvcr90.dll.30729.QFE': dll('MSVCR90.dll', (9, 2)),
                'msvcp90.dll.30729.QFE': dll('MSVCP90.dll'), 'wide_vcomp90.dll': dll('vcomp90.dll', machine=0x8664)}}})
        patch = mock.patch.dict(os.environ, {'HOMEPORT_PEEL_TOOLS': tools})
        patch.start(), self.addCleanup(patch.stop)

    def missing(self, *names):  # by a 32-bit program
        return [{'kind': 'runtime', 'what': 'Microsoft Visual C++ 2008 libraries', 'state': 'missing', 'more': '', 'libraries': list(names)}]

    def put(self, *path):
        path = os.path.join(self.base, *path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(b'MZ a package')
        return path

    def test_what_a_dll_calls_itself(self):
        for data, answer in ((dll('MSVCR90.dll', (1, 2)), ('msvcr90.dll', (1, 2))), (dll('x.dll', machine=0x8664), None), (b'MZ', None), (b'', None)):
            path = os.path.join(self.work, 'thing')
            with open(path, 'wb') as f:
                f.write(data)
            self.assertEqual(runtimes.library(path), answer)

    def test_a_64_bit_program_gets_64_bit_libraries(self):
        path = os.path.join(self.work, 'thing')
        with open(path, 'wb') as f:
            f.write(dll('MSVCR90.dll', (1, 2), 0x8664))
        self.assertEqual(runtimes.library(path, runtimes.X64), ('msvcr90.dll', (1, 2)))
        self.put('copy', 'vcredist_x86.exe')
        both = runtimes.Runtimes(self.work, self.game, self.game)
        wide = [{'kind': 'processor', 'what': '64-bit x86', 'state': 'partly', 'more': ''}]
        self.assertEqual(list(both.of(wide + self.missing('msvcr90.dll', 'vcomp90.dll'))), ['vcomp90.dll'])
        self.assertEqual(list(both.of(self.missing('msvcr90.dll', 'vcomp90.dll'))), ['msvcr90.dll'])

    def test_a_package_in_the_game_or_beside_it(self):
        for place in (('copy', 'Game', 'Redist', 'vcredist_x86.exe'), ('copy', 'vcredist_x86.exe')):
            path = self.put(*place)
            r = runtimes.Runtimes(self.work, self.game, self.game)
            found = r.findings(lambda path: self.missing('msvcp90.dll', 'msvcr90.dll'))('Game.exe')
            self.assertEqual((found[0]['state'], found[0]['more']), ('partly', 'Homeport takes them out of vcredist_x86.exe'))
            os.remove(path)
        self.put('copy', 'Other game', 'vcredist_x86.exe')     # somebody else's folder is not looked into
        self.assertFalse(runtimes.Runtimes(self.work, self.game, self.game).of(self.missing('msvcr90.dll')))

    def test_a_package_in_a_zip(self):
        zipped = os.path.join(self.base, 'copy', 'game.zip')
        with zipfile.ZipFile(zipped, 'w') as z:
            z.writestr('Game/redist/vcredist_x86.exe', b'MZ a package')
        [package] = runtimes.packages(self.work, zipped)
        with open(package, 'rb') as f:
            self.assertEqual(f.read(), b'MZ a package')

    def test_what_a_package_lacks_stays_missing(self):
        self.put('copy', 'vcredist_x86.exe')
        found = runtimes.Runtimes(self.work, self.game, self.game).findings(lambda path: self.missing('msvcr90.dll', 'vcomp90.dll'))('Game.exe')
        self.assertEqual(found[0]['state'], 'missing')

    def test_the_newest_goes_beside_the_program(self):
        self.put('copy', 'vcredist_x86.exe')
        exe, to = os.path.join(self.game, 'bin', 'Game.exe'), os.path.join(self.base, 'app')
        brought = runtimes.Runtimes(self.work, self.game, self.game).bring(self.missing('msvcr90.dll'), exe, self.game, to)
        self.assertEqual(brought, [os.path.join(to, 'bin', 'msvcr90.dll')])
        self.assertEqual(runtimes.library(brought[0]), ('msvcr90.dll', (9, 2)))
        self.assertEqual(os.listdir(self.game), [])     # the player's own folder stays as it was


if __name__ == '__main__':
    unittest.main()
