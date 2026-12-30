#!/usr/bin/env python3
"""Microsoft's libraries: known by name and by what the file says of itself, never converted, and told of before anything is built."""
import contextlib, io, json, os, sys, tempfile, unittest, zipfile
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', '..', 'convert'), os.path.join(HERE, '..', '..', 'convert', 'translate'), os.path.join(HERE, '..', '..', 'app')]
import convert, left_out, microsoft, runtimes, survey
from test_converter import RET, convert_main, text_functions, write_fixture


def record(first_name, maker='Microsoft Corporation'):
    """What a version record says, as the files have it."""
    said = {'CompanyName': maker, 'FileDescription': 'A library', 'OriginalFilename': first_name}
    return b''.join((key + '\0').encode('utf-16le') + b'\0' * (len(key) % 2 * 2) + (value + '\0').encode('utf-16le') for key, value in said.items() if value)


class Microsofts(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name

    def put(self, name, maker=None, first_name=None, **options):
        path = write_fixture(self.folder, name, **options)
        if maker:
            with open(path, 'ab') as f:
                f.write(record(first_name or os.path.basename(name), maker))
        return path

    def game(self, *imports, name='game.exe'):
        return write_fixture(self.folder, name, dll=False, imagebase=0x400000, imports=[(library, ['Thing']) for library in imports])

    def test_names(self):
        for name in 'msvcr71 msvcp140_atomic_wait MSVCP90 vcruntime140_1 concrt140 vcomp90 mfc42 mfc90u mfc140enu atl atl90 ucrtbase d3dcompiler_47 d3dx9_43 d3dx10_43 dplayx dbghelp msvcr90d'.split():
            self.assertTrue(microsoft.by_name(name), name)
        for name in 'atlantis atlas engine zlib1 libstdc++-6 msvc_helper_of_mine mfcgame sdl2 fmodex binkw32 e2mfc physxloader'.split():
            self.assertFalse(microsoft.by_name(name), name)
        for name in 'dbghelp d3dx9_43 dplayx ucrtbase'.split():   # no reason to refuse a game
            self.assertFalse(microsoft.is_brought(name), name)

    def test_the_name_and_the_record_both_count(self):
        self.assertTrue(microsoft.is_microsofts(self.put('msvcp90.dll', 'Microsoft Corporation')))
        self.assertTrue(microsoft.is_microsofts(self.put('renamed.dll', 'Microsoft Corporation', 'MSVCP90.DLL')))
        self.assertFalse(microsoft.is_microsofts(self.put('msvcp90.dll', 'A small company')))
        self.assertFalse(microsoft.is_microsofts(self.put('msvcp90.dll')))
        self.assertFalse(microsoft.is_microsofts(self.put('engine.dll', 'Microsoft Corporation')))      # a game of theirs
        self.assertFalse(microsoft.is_microsofts(os.path.join(self.folder, 'gone.dll')))

    def test_the_converter_refuses_a_program_that_needs_one(self):
        exe, out = self.game('msvcp90'), os.path.join(self.folder, 'code')
        for prepare in (lambda: None, lambda: self.put('msvcp90.dll', 'Microsoft Corporation', exports=[('Thing', None, 0x1000)])):    # not there, or there
            prepare()
            with self.assertRaises(SystemExit) as why:
                convert_main(exe, out)
            self.assertIn('needs msvcp90.dll: it is Microsoft', str(why.exception))
        self.put('msvcp90.dll', 'A small company', exports=[('Thing', None, 0x1000)])
        convert_main(exe, out)      # with that name, and a game's own

    def test_a_dll_that_needs_one_is_left_out(self):
        self.put('plugin.dll', imports=[('mfc90u', ['Thing'])])
        code = convert_main(self.game(), os.path.join(self.folder, 'code'), '--module', os.path.join(self.folder, 'plugin.dll'))
        self.assertIn('left out: plugin.dll: needs mfc90u.dll: it is Microsoft', code)

    def test_the_kit_comes_before_a_copy(self):
        exe, copy = self.game('d3dx9_43'), self.put('d3dx9_43.dll', 'Microsoft Corporation', exports=[('Thing', None, 0x1000)])
        code = convert_main(exe, os.path.join(self.folder, 'code'), '--module', copy)
        self.assertNotIn('left out', code)
        with open(os.path.join(self.folder, 'code', 'program.c')) as f:
            self.assertNotIn('"d3dx9_43.dll", 0x', f.read())

    def test_what_is_needed_at_the_start(self):
        self.put('parts/engine.dll', imports=[('msvcr99', ['Thing']), ('game', ['Thing']), ('kernel32', ['Sleep'])])
        exe = self.game('engine', 'msvcp90', 'd3dx9_43', 'dbghelp')
        self.assertEqual(survey.microsofts_needed([exe], False, set()), ['msvcp90.dll', 'msvcr99.dll'])
        self.put('msvcr99.dll', 'Microsoft Corporation')
        self.assertEqual(survey.microsofts_needed([exe], False, set()), ['msvcp90.dll', 'msvcr99.dll'])
        self.put('msvcr99.dll', 'A small company')
        self.assertEqual(survey.microsofts_needed([exe], False, set()), ['msvcp90.dll'])
        self.assertEqual(survey.microsofts_needed([self.game('kernel32'), self.put('driver.dll', imports=[('mfc71', ['Thing'])])], False, set()), ['mfc71.dll'])

    def test_the_add_ons_of_directx(self):
        """The kit has some of their calls. A copy beside the game changes nothing."""
        self.put('d3dx11_43.dll', 'Microsoft Corporation')
        exe = self.game('d3dx11_43', 'd3dcompiler_42', 'd3dcompiler_47', 'd3dx9_43') # the kit answers for 47 itself
        self.assertEqual(survey.microsofts_needed([exe], False, set()), ['d3dcompiler_42.dll', 'd3dx11_43.dll'])
        self.assertEqual(survey.microsofts_needed([exe], False, {'Thing'}), [])
        self.put('d3dx11_43.dll', 'A small company', exports=[('Thing', None, 0x1000)])
        self.assertEqual(survey.microsofts_needed([self.game('d3dx11_43')], False, set()), [])

    def test_the_survey_says_it_once(self):
        self.put('engine.dll', imports=[('msvcp90', ['Thing'])])
        self.put('msvcp90.dll', 'Microsoft Corporation')
        found = survey.survey(self.game('engine'), set(), set())['found']
        self.assertEqual([f['what'] for f in found if 'msvcp90' in f['what'] + f['more']], ['msvcp90.dll'])
        self.assertEqual([f['kind'] for f in found if f['state'] == survey.MISSING], ['runtime'])

    def test_the_words(self):
        self.assertEqual(runtimes.refusal(['msvcp90.dll']), ("This game needs Microsoft's msvcp90.dll.", 'Its terms do not allow Homeport to convert it, and Homeport has no library of its own for it yet.'))
        what, more = runtimes.refusal(['mfc90u.dll', 'msvcp90.dll', 'vcomp90.dll'])
        self.assertEqual(what, "This game needs Microsoft's mfc90u.dll, msvcp90.dll and vcomp90.dll.")
        self.assertIn('Their terms', more)

    def test_only_what_a_recipe_names_has_to_start(self):
        there = ['/game/a.dll', '/game/plugins/B.dll']
        self.assertEqual(runtimes.named({'modules': ['*.dll', 'plugins/b.dll']}, there), there[1:])
        self.assertEqual(runtimes.named({}, there), [])

    def test_asked_as_the_app_asks(self):
        import make_game
        exe = self.game('msvcp90')
        fake = mock.patch.object(make_game, 'child_environment', lambda: dict(os.environ))
        with fake, mock.patch.dict(sys.modules):
            self.assertEqual(runtimes.needed(lambda command, env, wait: (0, json.dumps(survey.microsofts_needed(command[4:], False, set())), False), {}, exe, []), ['msvcp90.dll'])
            self.assertEqual(runtimes.needed(lambda command, env, wait: (1, 'Traceback', False), {}, exe, []), [])


if __name__ == '__main__':
    unittest.main()
