#!/usr/bin/env python3
"""app/more_programs.py: a game of several programs, from its recipe to the files of its app."""
import hashlib
import os
import pathlib
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / 'app'))
import make_game
import more_programs

SUM = hashlib.sha256(b'MZ setup').hexdigest()
SETUP = {'path': 'Tools/Setup.exe', 'sha256': SUM, 'role': 'setup', 'title': 'Setup'}


def problems(*programs):
    return more_programs.problems(list(programs), 'game.exe', lambda p: make_game.relative_pattern(p, glob=False))


class TheRecipe(unittest.TestCase):
    def test_good(self):
        self.assertEqual(problems(SETUP, dict(SETUP, path='help.exe', role='helper', modules=['a.dll']), {'path': 'x.exe', 'sha256': SUM, 'role': 'part'}), [])
        self.assertEqual(more_programs.problems(None, 'game.exe', None), [])

    def test_bad(self):
        for change, told in (({'path': '../setup.exe'}, 'relative path'), ({'path': 'a\tb.exe'}, 'relative path'), ({'path': 'GAME.exe'}, 'twice'), ({'sha256': 'A' * 64}, 'sha256'),
                             ({'role': 'game'}, 'role'), ({'title': ' '}, 'title'), ({'more': 1}, 'unknown'), ({'modules': ['/a.dll']}, 'modules')):
            with self.subTest(change):
                self.assertIn(told, ' '.join(problems(dict(SETUP, **change))))
        self.assertIn('title', problems({k: v for k, v in SETUP.items() if k != 'title'})[0])
        self.assertTrue(problems(*[SETUP] * 9) and more_programs.problems({}, 'game.exe', None))


class ThePieces(unittest.TestCase):
    def setUp(self):
        self.place = tempfile.TemporaryDirectory()
        self.addCleanup(self.place.cleanup)
        self.root = pathlib.Path(self.place.name)
        self.recipe = {'id': 'demo', 'title': 'Demo', 'program': {'path': 'game.exe', 'sha256': SUM, 'version': '1'}, 'starts': ['0x1'], 'programs': [SETUP]}

    def test_found_in_another_case(self):
        (self.root / 'tools').mkdir()
        (self.root / 'tools/setup.EXE').write_bytes(b'MZ setup')
        self.assertEqual(more_programs.find(self.recipe, str(self.root)), [(SETUP, str(self.root / 'tools/setup.EXE'))])
        (self.root / 'tools/setup.EXE').write_bytes(b'MZ other')
        with self.assertRaisesRegex(ValueError, 'another version of Demo'):
            more_programs.find(self.recipe, str(self.root))

    def test_missing(self):
        with self.assertRaisesRegex(ValueError, 'programs are missing'):
            more_programs.find(self.recipe, str(self.root))

    def test_into_the_app(self):
        contents, exe = self.root / 'Demo.app/Contents', self.root / 'Setup.exe'
        for folder in ('MacOS', 'Frameworks', 'Resources/game'):
            (contents / folder).mkdir(parents=True)
        exe.write_bytes(b'MZ setup')
        (self.root / 'runner').write_bytes(b'before' + more_programs.LIBRARY + b'after')
        os.chmod(self.root / 'runner', 0o755)
        asked = []

        def make_code(recipe, path, folder, modules, look, name):
            asked.append((recipe, path, modules, name))
            made = pathlib.Path(folder, 'libgame.dylib')
            made.write_bytes(b'code')
            return str(made)

        runners = more_programs.add(self.recipe, [(SETUP, str(exe))], str(self.root), str(self.root), str(contents), make_code, lambda _: str(self.root / 'runner'), lambda _: None)
        self.assertEqual(runners, [str(contents / 'MacOS/demo-1')])
        self.assertEqual((contents / 'MacOS/demo-1').read_bytes(), b'before@rpath/libgam1.dylib\0after')
        self.assertTrue(os.access(runners[0], os.X_OK))
        self.assertEqual((contents / 'Frameworks/libgam1.dylib').read_bytes(), b'code')
        self.assertEqual((contents / 'Resources/game/Tools/Setup.exe').read_bytes(), b'MZ setup')
        self.assertEqual((contents / 'Resources/programs.txt').read_text(), 'game\tdemo\tgame.exe\nsetup\tdemo-1\tTools/Setup.exe\n')
        self.assertEqual(more_programs.for_the_window(self.recipe), [{'title': 'Setup', 'runner': 'demo-1'}])
        recipe, path, modules, library = asked[0]
        self.assertEqual((recipe['id'], recipe['program'], path, modules, library), ('demo', SETUP, str(exe), [], 'libgam1.dylib'))
        self.assertNotIn('starts', recipe)  # they are addresses in the main program

    def test_those_that_the_trial_asked_for(self):
        (self.root / 'Tools').mkdir()
        for name in ('game.exe', 'Tools/Setup.exe', 'Tools/Engine.exe', 'server.exe', 'packed.exe'):
            (self.root / name).write_bytes(b'MZ ' + name.encode())
        asked = [('helper', 'tools/engine.exe'), *(('part', p) for p in ('Tools/Engine.exe', 'Tools/setup.exe', 'game.exe', 'gone.exe', 'packed.exe', 'server.exe'))]
        found = more_programs.newly(self.recipe, str(self.root), asked, lambda path: 'packed' not in path)
        self.assertEqual([(p['path'], p['role']) for p, _ in found], [('Tools/Engine.exe', 'helper'), ('server.exe', 'part')])
        self.assertEqual(problems(*(p for p, _ in found)), [])
        full = dict(self.recipe, programs=[dict(SETUP, path=f'{n}.exe') for n in range(more_programs.MOST)])
        self.assertEqual(more_programs.newly(full, str(self.root), asked, lambda path: True), [])

    def test_one_program_has_no_list(self):
        more_programs.write_list(dict(self.recipe, programs=[]), str(self.root))
        self.assertFalse((self.root / 'programs.txt').exists())

    def test_a_runner_without_the_name(self):
        (self.root / 'runner').write_bytes(b'nothing')
        with self.assertRaises(ValueError):
            more_programs.put_runner(str(self.root / 'runner'), str(self.root / 'out'), 'libgam1.dylib')


if __name__ == '__main__':
    unittest.main()
