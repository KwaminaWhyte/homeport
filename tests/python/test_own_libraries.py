#!/usr/bin/env python3
"""Our own build of a library of Microsoft's: it comes before a copy beside the game, and a game that brings none gets it too."""
import os, sys, tempfile, unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.join(HERE, '../../convert'), os.path.join(HERE, '../../app')]
import check_game, convert, convert64, found_modules, microsoft, own_libraries, survey
from test_converter import convert_main, write_fixture
from test_runtimes import record


class OwnLibraries(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = os.path.join(folder.name, 'game')
        self.own = os.path.join(folder.name, 'own')
        self.ours = write_fixture(self.own, '32/msvcp140.dll', exports=[('Thing', None, 0x1000)])
        places = mock.patch.object(own_libraries, 'FOLDERS', [self.own])
        places.start()
        self.addCleanup(places.stop)

    def game(self, *names, library='msvcp140'):
        return write_fixture(self.folder, 'game.exe', dll=False, imagebase=0x400000, imports=[(library, list(names))])

    def microsofts(self, name='msvcp140.dll'):
        path = write_fixture(self.folder, name, exports=[('Thing', None, 0x1000), ('Other', None, 0x1000)])
        with open(path, 'ab') as f:
            f.write(record(os.path.basename(name)))
        return path

    def found(self, exe, *extra):
        return [m.path for m in convert.discover_modules(exe, convert.Program(exe), extra)]

    def test_with_and_without_a_copy(self):
        exe = self.game('Thing')
        self.assertEqual(self.found(exe), [self.ours])
        copy = self.microsofts()
        self.assertEqual(self.found(exe), [self.ours])
        self.assertEqual(self.found(exe, copy), [self.ours])
        self.assertEqual(self.found(self.game('Sleep', library='kernel32')), [])

    def test_a_dll_of_the_game_that_asks_for_it(self):
        engine = write_fixture(self.folder, 'engine.dll', exports=[('Run', None, 0x1000)], imports=[('MSVCP140', ['Thing'])])
        self.assertEqual(self.found(self.game('Run', library='engine')), [engine, self.ours])

    def test_only_for_the_same_processor(self):
        self.assertEqual(own_libraries.path_of('MSVCP140', lambda path: own_libraries.machine_of(path) == 0x14c), self.ours)
        self.assertIsNone(own_libraries.path_of('MSVCP140', lambda path: own_libraries.machine_of(path) == 0x8664))
        self.assertIsNone(own_libraries.path_of('MSVCP90'))
        self.assertTrue(own_libraries.is_ours(self.ours))
        self.assertFalse(own_libraries.is_ours(os.path.join(self.folder, 'msvcp140.dll')))

    def test_a_name_that_ours_lacks(self):
        out = os.path.join(self.folder, 'code')
        convert_main(self.game('Thing', 'Schedule'), out)        # it stops there by its name when it calls it
        with open(os.path.join(out, 'program.c')) as f:
            self.assertRegex(f.read(), r'(?i)"msvcp140(\.dll)?", "Schedule"')

    def test_a_name_that_ours_lacks_in_64_bits(self):
        def module(path):
            return mock.Mock(path=path, library='MSVCP140', export_at=lambda symbol: None)
        asked = 'Schedule', {}, set(), 'game.exe'
        self.assertEqual(convert64.resolve_export(module(self.ours), *asked), ('import', 'MSVCP140', 'Schedule'))
        with self.assertRaises(SystemExit):
            convert64.resolve_export(module(os.path.join(self.folder, 'msvcp140.dll')), *asked)

    def test_the_report(self):
        def said(*names):
            return {f['what']: f for f in survey.survey(self.game(*names), set(), set())['found']}
        self.microsofts()
        self.assertEqual(said('Thing')['msvcp140.dll']['state'], survey.WORKS)
        lacking = said('Thing', 'Other')
        self.assertEqual((lacking['msvcp140.dll']['state'], lacking['a part of msvcp140.dll']['state']), (survey.PART, survey.OPTIONAL))
        self.assertIn('not there yet: Other', lacking['a part of msvcp140.dll']['more'])
        self.assertNotIn('std::async', lacking)
        task = '?_Schedule_chore@details@Concurrency@@YAHPAU_Threadpool_chore@12@@Z'
        lacking = said('Thing', task)
        self.assertEqual(lacking['std::async']['state'], survey.MISSING)
        self.assertIn(task, lacking['std::async']['more'])
        self.assertNotIn('a part of msvcp140.dll', lacking)
        self.assertIn('cannot do std::async yet', ' '.join(check_game.judge(list(lacking.values()))[2]))
        self.assertEqual(survey.microsofts_needed([self.game('Thing')], False, set()), [])
        self.assertEqual(survey.microsofts_needed([self.game('Thing', library='msvcp90')], False, set()), ['msvcp90.dll'])

    def test_one_that_a_game_loads_while_it_plays(self):
        home, program = os.path.join(self.folder, 'home'), 'game'
        kept = os.path.join(home, 'Library/Application Support', program, 'not converted')
        os.makedirs(kept)
        copy = self.microsofts()
        sha = found_modules.digest(copy)
        os.rename(copy, os.path.join(kept, sha + '.dll'))
        with open(os.path.join(kept, 'list.txt'), 'w') as f:
            f.write(f'{sha} C:\\Game\\msvcp140.dll'.replace('\\', '/') + '\n')
        trials = found_modules.Trials(self.folder, [])
        self.assertEqual((trials.new(home, program), trials.microsofts), ([self.ours], []))


class Built(unittest.TestCase):
    def has(self, library, names, count):
        ours = os.path.join(ROOT, 'kit', 'third_party', 'cpp', 'out', '32', library)
        if not os.path.exists(ours):
            self.skipTest('kit/third_party/cpp is not built')
        with open(os.path.join(ROOT, 'tests', 'cpp', names), encoding='utf-8') as f:
            wanted = f.read().split()
        self.assertEqual(len(wanted), count)
        self.assertEqual(sorted(set(wanted) - own_libraries.names_of(ours)), [])
        self.assertFalse(microsoft.is_microsofts(ours))

    def test_msvcp71_has_what_a_game_imports(self):
        """The names in the import tables of Advanced Strategic Command 1.16.4 (GPL), its two programs and paragui.dll, and of a game of 2003."""
        self.has('msvcp71.dll', 'old71_names.txt', 68)

    def test_mfc71_has_what_a_game_imports(self):
        """The functions that a game of 2003 imports, by their numbers and by the names that go with them."""
        self.has('mfc71.dll', 'mfc71_names.txt', 412)

    def test_msvcp90_has_what_a_game_imports(self):
        """The names that a game of 2013 imports. FreeCAD 0.13 (LGPL) imports 44 of them too."""
        self.has('msvcp90.dll', 'old90_names.txt', 62)

    def test_vcomp90_has_what_a_program_imports(self):
        """The names in the import tables of GraphicsMagick 1.3.36 (MIT): its library and its picture of all colours."""
        self.has('vcomp90.dll', 'openmp_names.txt', 17)


if __name__ == '__main__':
    unittest.main()
