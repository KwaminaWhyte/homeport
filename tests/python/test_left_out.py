#!/usr/bin/env python3
"""DLLs that cannot be converted, or that Windows would not load either: the game goes on without them, unless it cannot start then.
And programs and DLLs that come packed with UPX."""
import os, struct, sys, tempfile, unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', '..', 'convert'), os.path.join(HERE, '..', '..', 'convert', 'translate')]
import convert, survey, upx
from test_converter import RET, convert_main, minimal_pe, mov_eax, text_functions, write_fixture
from test_upx import ROOM, program
from upx_fixtures import pack


def put(path, at, form, *values):
    """Writes into the optional header of a program."""
    with open(path, 'r+b') as f:
        data = f.read()
        f.seek(struct.unpack_from('<I', data, 0x3c)[0] + 24 + at)
        f.write(struct.pack(form, *values))


class Leaving(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name

    def dll(self, name, base=0x10000000, **options):
        return write_fixture(self.folder, name, imagebase=base, **options)

    def game(self, imports=(), **options):
        return write_fixture(self.folder, 'game.exe', dll=False, imagebase=0x400000, imports=imports, **options)

    def convert(self, exe, *modules):
        """(what the converter says, program.c)"""
        out = os.path.join(self.folder, 'code')
        said = convert_main(exe, out, *(part for m in modules for part in ('--module', m)))
        with open(os.path.join(out, 'program.c')) as f:
            return said, f.read()

    def refused(self, exe, *modules):
        with self.assertRaises(SystemExit) as why:
            self.convert(exe, *modules)
        return str(why.exception)

    def found(self, exe):
        return {f['what']: f for f in survey.survey(exe, survey.bridge_calls(), set())['found']}

    def test_a_dll_of_nothing_but_resources(self):
        texts = self.dll('texts.dll')
        put(texts, 16, '<I', 0)                                 # no entry point
        put(texts, 224 + 36, '<I', 0x40000040)                  # and its first section is not code
        said, code = self.convert(self.game(), texts)
        self.assertIn('1 DLLs: texts.dll', said)
        self.assertRegex(code, r'"texts.dll", 0x10000000u, guest_module_0_image, 0x[0-9a-f]+u, 0x0u,')
        self.assertIn('guest_left_out[] = {\n    {0, 0}}', code)

    def test_a_dll_with_more_names_than_pefile_reads_by_itself(self):
        many = self.dll('many.dll', exports=[(f'Name{i:05}', i + 1, 0x1000) for i in range(9000)])
        said, _ = self.convert(self.game([('many', ['Name00000', 'Name08999'])]), many)
        self.assertIn('1 DLLs: many.dll', said)
        self.assertNotIn('left out', said)

    def test_a_dll_that_windows_cannot_load(self):
        core = self.dll('core.dll', exports=[('Here', 1, 0x1000)])
        lost = self.dll('lost.dll', 0x10100000, imports=[('core', ['NotHere'])], exports=[('Draw', 1, 0x1000)])
        above = self.dll('above.dll', 0x10200000, imports=[('lost', ['Draw'])], exports=[('Top', 1, 0x1000)])
        said, code = self.convert(self.game([('core', ['Here'])]), core, lost, above)
        self.assertIn('left out: lost.dll: CORE does not export NotHere', said)
        self.assertIn('left out: above.dll: needs lost.dll: CORE does not export NotHere', said)
        self.assertIn('1 DLLs: core.dll', said)
        self.assertIn('    {"ABOVE", 127u},\n    {"LOST", 127u},\n    {0, 0}};', code)
        message = self.refused(self.game([('above', ['Top'])]))
        self.assertIn('needs above.dll: needs lost.dll: CORE does not export NotHere', message)

    def test_a_plug_in_that_wants_what_the_program_does_not_have(self):
        good = self.dll('good.dll', imports=[('game', ['Here'])])
        asks = self.dll('asks.dll', 0x10100000, imports=[('game', ['NotHere'])])
        said, code = self.convert(self.game(exports=[('Here', 1, 0x1000)]), good, asks)
        self.assertIn('left out: asks.dll: GAME does not export NotHere', said)
        self.assertIn('1 DLLs: good.dll', said)
        self.assertIn('    {"ASKS", 127u},\n    {0, 0}};', code)

    def test_a_dll_that_cannot_be_converted(self):
        protected = self.dll('locked.dll', section_names=('.text', '.vmp0'), exports=[('Go', 1, 0x1000)])
        net = self.dll('net.dll', dotnet=True)
        broken = os.path.join(self.folder, 'broken.dll')
        with open(broken, 'wb') as f:
            f.write(b'MZ')
        said, code = self.convert(self.game(delay_imports=[('locked', ['Go'])]), protected, net, broken)
        self.assertIn('left out: locked.dll: VMProtect or Themida', said)
        self.assertIn('left out: net.dll: .NET program', said)
        self.assertIn('left out: broken.dll: not a', said)
        self.assertIn('    {"BROKEN", 126u},\n    {"LOCKED", 126u},\n    {"NET", 126u},\n', code)
        self.assertIn('needs locked.dll: VMProtect or Themida', self.refused(self.game([('locked', ['Go'])])))

    def test_what_is_only_looked_up_when_it_is_called(self):
        self.dll('late.dll', exports=[('There', 1, 0x1000)])
        said, code = self.convert(self.game(delay_imports=[('late', ['There', 'NotThere'])]))
        self.assertNotIn('left out', said)
        self.assertRegex(code, r'\{0x[0-9a-f]+u, "LATE", "NotThere"\}')

    def test_the_check_looks_into_the_libraries(self):
        self.dll('core.dll', exports=[('Here', 1, 0x1000)])
        self.dll('lost.dll', 0x10100000, imports=[('core', ['NotHere'])], exports=[('Draw', 1, 0x1000)])
        found = self.found(self.game([('lost', ['Draw']), ('core', ['Here'])]))
        self.assertEqual(found['lost.dll']['state'], survey.MISSING)
        self.assertIn('CORE does not export NotHere', found['lost.dll']['more'])
        self.assertEqual(found['core.dll']['state'], survey.PART)
        found = self.found(self.game([('core', ['Here'])], delay_imports=[('lost', ['Draw'])]))
        self.assertEqual(found['lost.dll']['state'], survey.OPTIONAL)
        self.assertEqual(self.found(self.game([('core', ['Here', 'Gone'])]))['core.dll']['state'], survey.MISSING)

    def test_the_calls_of_its_libraries_count(self):
        self.dll('core.dll', imports=[('kernel32', ['Sleep', 'NobodyHasThis'])], exports=[('Here', 1, 0x1000)])
        found = self.found(self.game([('core', ['Here'])]))
        self.assertEqual(found['1 of the Windows calls of core.dll']['more'], 'not there: NobodyHasThis')


class Converting(unittest.TestCase):
    def test_packed_files_are_converted_as_if_they_were_not(self):
        with tempfile.TemporaryDirectory() as folder:
            def convert_it(packing):
                parts = os.path.join(folder, str(packing))
                os.makedirs(parts)
                exe, out = os.path.join(parts, 'game.exe'), os.path.join(parts, 'code')
                library = program()
                main = minimal_pe(imports=[('game', ['Seven']), ('kernel32', ['Sleep'])], code=text_functions(b'\xe8\x0b\0\0\0' + RET, mov_eax(3))[:0x180] + bytes(0x80))
                for name, data in (('game.exe', main), ('game.dll', library)):
                    with open(os.path.join(parts, name), 'wb') as f:
                        f.write(pack(data, names=ROOM) if packing else data)
                # A program and a DLL of one name are the same library to the converter.
                os.rename(exe, exe := os.path.join(parts, 'start.exe'))
                convert_main(exe, out)
                found = survey.survey(exe, survey.bridge_calls(), set())['found']
                files = {}
                for name in sorted(os.listdir(out)):
                    with open(os.path.join(out, name), 'rb') as f:
                        files[name] = f.read()
                return files, found
            (plain, _), (packed, found) = convert_it(False), convert_it(True)
            self.assertFalse([f for f in found if f['kind'] == 'protection'])
            unpacked = packed.pop('unpacked.exe')
            self.assertEqual(unpacked[:2], b'MZ')
            self.assertFalse(upx.is_packed(unpacked))
            self.assertEqual({n: t for n, t in packed.items() if n[:4] == 'code'}, {n: t for n, t in plain.items() if n[:4] == 'code'})
            self.assertEqual(packed['program.h'], plain['program.h'])

    def test_a_changed_one_is_told_apart(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, 'game.exe')
            with open(path, 'wb') as f:
                f.write(pack(minimal_pe(imports=[('kernel32', ['Sleep'])])).replace(b'UPX!', b'ABC!'))
            with self.assertRaises(SystemExit) as why:
                convert.Program(path)
            self.assertIn('changed so that it cannot be unpacked', str(why.exception))
            found = [f for f in survey.survey(path, survey.bridge_calls(), set())['found'] if f['kind'] == 'protection']
            self.assertEqual([(f['what'], f['state']) for f in found], [('UPX', survey.NEVER)])


if __name__ == '__main__':
    unittest.main()
