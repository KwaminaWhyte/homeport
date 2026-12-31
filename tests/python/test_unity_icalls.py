#!/usr/bin/env python3
"""The Unity Mono icall metadata reader: primitive signatures, this, and stack argument sizes."""
import os, re, sys, tempfile, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'convert', 'unity'), os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert', 'translate'), os.path.join(ROOT, 'tests', 'python')]
os.path.join(ROOT, 'app') not in sys.path and sys.path.insert(0, os.path.join(ROOT, 'app'))
import icall_model as M
import convert, convert64
import unity
from test_converter import write_fixture


def read(place):
    with open(os.path.join(ROOT, place), encoding='utf-8') as f:
        return f.read()


class UnityIcalls(unittest.TestCase):
    def test_primitive_signature(self):
        # static int M(float, double, int*) with a three-byte signature
        sig = bytes([0x00, 0x03, 0x08, 0x0c, 0x0d, 0x0f, 0x08])
        ret, args, hasthis, generic = M.parse_method_sig(M.Reader(sig), None, None)
        self.assertEqual((ret.kind, ret.size, hasthis, generic), ('i', 4, False, False))
        self.assertEqual([(a.kind, a.size) for a in args], [('r4', 4), ('r8', 8), ('i', 8)])

    def test_instance_signature_adds_this(self):
        sig = bytes([0x20, 0x01, 0x01, 0x08])
        ret, args, hasthis, generic = M.parse_method_sig(M.Reader(sig), None, None)
        self.assertEqual((ret.kind, hasthis, generic), ('void', True, False))
        self.assertEqual([(a.kind, a.size, a.name) for a in args], [('i', 8, 'this'), ('i', 4, '')])

    def test_runtime_by_unity_year(self):
        self.assertEqual(unity.runtime_for(2021, 3), '2021.3')
        self.assertEqual(unity.runtime_for(6000, 0), '6000.0')
        # A 2022.3 engine asks for mono_gchandle_is_in_domain_v2 and two more, which the runtime of 2021.3 does not have.
        self.assertEqual(unity.runtime_for(2022, 3), '2022.3')
        self.assertEqual([unity.runtime_for(*v) for v in ((2019, 4), (2020, 3), (2022, 1), (2023, 2), (6000, 1), (6000, 7))],
                         ['2021.3', '2021.3', '2022.3', '6000.0', '6000.0', '6000.0'])

    def test_every_runtime_is_carried_fetched_and_checked(self):
        named = {'app/parts.sh': 'for year in ' + ' '.join(unity.RUNTIMES) + '; do', 'kit/third_party/mono/fetch.sh': 'set -- ' + ' '.join(unity.RUNTIMES)}
        for place, words in named.items():
            self.assertIn(words, read(place))
        for year in unity.RUNTIMES:
            self.assertIn(f'"mono/{year}/libmonoboehm-2.0.1.dylib"', read('app/window/MacCheck.swift'))
            self.assertIn(f'unity-{year}-mbe.patch', read('app/licences.py'))
            self.assertTrue(os.path.isfile(os.path.join(ROOT, f'kit/third_party/mono/patches/unity-{year}-mbe.patch')))
        self.assertIsNone(unity.runtime_for(0, 0))

    def test_the_games_own_mono_is_not_converted(self):
        # The engine names mono-2.0-bdwgc.dll, which lies in its folder. Converted, it would run in place of the Mac's runtime.
        line = next(line for line in read('convert/bridge64/bridge64_core.cpp').splitlines() if 'return library("MONO-2.0-BDWGC")' in line)
        names = re.findall(r'"(mono[^"]*)"\)', line)
        self.assertEqual(len(names), 3)
        for name in names:
            self.assertTrue(convert64.is_bridged(name), name)
        with tempfile.TemporaryDirectory() as folder:
            os.mkdir(os.path.join(folder, 'EmbedRuntime'))
            write_fixture(os.path.join(folder, 'EmbedRuntime'), 'mono-2.0-bdwgc.dll', exports=[('mono_jit_init', 1, 0x1000)])
            write_fixture(folder, 'helper.dll', exports=[('help', 1, 0x1000)])
            exe = write_fixture(folder, 'game.exe', dll=False, imagebase=0x400000, code=b'\xc3\0mono-2.0-bdwgc.dll\0helper.dll\0')
            taken = convert.discover_modules(exe, convert.Program(exe), is_bridged=convert64.is_bridged, look=folder)
            self.assertEqual([os.path.basename(m.path) for m in taken], ['helper.dll'])


if __name__ == '__main__':
    unittest.main()
