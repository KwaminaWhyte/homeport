#!/usr/bin/env python3
"""The Unity Mono icall metadata reader: primitive signatures, this, and stack argument sizes."""
import os, re, sys, tempfile, types, unittest
from unittest import mock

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
        self.assertEqual([unity.runtime_for(*v) for v in ((2018, 1), (2020, 2), (2021, 1), (2021, 2), (2022, 1), (2023, 2), (6000, 1), (6000, 7))],
                         ['2020.3', '2020.3', '2020.3', '2021.3', '2022.3', '6000.0', '6000.0', '6000.0'])
        self.assertIsNone(unity.runtime_for(2017, 4))

    def test_a_unity_older_than_every_runtime_is_told_before_anything_is_built(self):
        import check_game
        with tempfile.TemporaryDirectory() as base:
            exe = os.path.join(base, 'Game.exe')
            for name in ('Game.exe', 'UnityPlayer.dll', 'Game_Data/Managed/mscorlib.dll', 'MonoBleedingEdge/x'):
                os.makedirs(os.path.dirname(os.path.join(base, name)), exist_ok=True)
                open(os.path.join(base, name), 'wb').close()
            for version, old in (((2017, 4, '2017.4.40'), True), ((5, 6, '5.6.1'), True), ((2018, 1, '2018.1.0'), False), ((2020, 2, '2020.2.2.426360'), False), ((6000, 1, '6000.1.2'), False), ((0, 0, ''), False)):
                with mock.patch.object(unity, 'version_of', return_value=version):
                    found = unity.too_old(exe)
                self.assertEqual(bool(found), old, version)
                if old:
                    what, _, again = check_game.refusal(found)
                    self.assertEqual((what, again), (f'It is made with Unity {version[0]}.{version[1]}, and Homeport can run Unity games from 2018 on.', False))
            os.remove(os.path.join(base, 'UnityPlayer.dll'))
            self.assertEqual(unity.too_old(exe), [])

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

    def test_a_struct_is_laid_out_as_the_managed_code_says(self):
        """The rows are asked for the numbers that they hold. A row that has to look up another reads all tables, which took a minute."""
        I4, U1, R4 = 8, 5, 12
        name = lambda text: types.SimpleNamespace(TypeName=text, TypeNamespace='')

        def table(rows):
            return types.SimpleNamespace(rows=rows)

        def size_of(fields, explicit=(), declared=None):
            """`fields` are signatures; the type itself is row 1 and derives from the first type that another DLL has."""
            own = name('Own')
            own.Flags = types.SimpleNamespace(tdExplicitLayout=bool(explicit), tdClass=True)
            own.struct = types.SimpleNamespace(Extends_CodedIndex=1 << 2 | 1, FieldList_Index=1, MethodList_Index=1)
            flags = types.SimpleNamespace(fdStatic=False, fdLiteral=False)
            tables = types.SimpleNamespace(
                TypeDef=table([own]), TypeRef=table([name('ValueType')]), NestedClass=None,
                Field=table([types.SimpleNamespace(Name=f'f{n}', Flags=flags, Signature=types.SimpleNamespace(value=bytes([6, kind]))) for n, kind in enumerate(fields)]),
                FieldLayout=table([types.SimpleNamespace(Offset=at, struct=types.SimpleNamespace(Field_CodedIndex=n + 1)) for n, at in enumerate(explicit)]),
                ClassLayout=table([types.SimpleNamespace(PackingSize=0, ClassSize=declared, struct=types.SimpleNamespace(Parent_Index=1))] if declared else []))
            with tempfile.TemporaryDirectory() as empty:
                ctx = M.Ctx(empty)
            asm = {'file': 'Own.dll', 'tables': tables}
            ctx.index_types(asm)
            info = ctx.type_from_token(asm, 1 << 2, 'valuetype')
            return info.kind, info.size, info.align, info.hfa_count
        self.assertEqual(size_of([U1, I4]), ('struct', 8, 4, 0))
        self.assertEqual(size_of([R4, R4, R4]), ('struct', 12, 4, 3))
        self.assertEqual(size_of([I4, U1, U1, U1, U1], (0, 0, 1, 2, 3)), ('struct', 4, 4, 0))   # a colour: a number and its four bytes
        self.assertEqual(size_of([R4, R4], (0, 0)), ('struct', 4, 4, 0))                        # one number under two names
        self.assertEqual(size_of([U1], declared=24), ('struct', 24, 1, 0))

    def test_names_are_looked_for_only_where_names_can_be(self):
        data = b'\x01\0noise\0UnityEngine.Time::get_time\0\xffA::B::C\0more\0::last'
        words = M.named_calls(data)
        self.assertEqual(words.split(b'\0'), sorted([b'UnityEngine.Time::get_time', b'\xffA::B::C', b'::last']))
        for name in (b'UnityEngine.Time::get_time', b'Time::get', b'B::C', b'A::B', b'Time::set', b'noise::', b'::last'):
            self.assertEqual(name in words, name in data, name)
        self.assertEqual(M.named_calls(b'nothing'), b'')


if __name__ == '__main__':
    unittest.main()
