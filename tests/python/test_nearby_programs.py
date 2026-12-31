#!/usr/bin/env python3
"""app/nearby_programs.py and app/player_files.py: the programs beside a game that belong to it, among them the one that sets it up, and what
its installer puts into the player's own folders."""
import os, pathlib, plistlib, sys, tempfile, unittest
from unittest import mock

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parents[1] / 'app')]
import check_game, found_modules, make_game, more_programs, nearby_programs, peel_fixtures as fix, player_files, trial


class Case(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = pathlib.Path(folder.name).resolve()

    def put(self, name, data=b''):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        return str(path)


class Nearby(Case):
    def test_names_in_the_game(self):
        words = b'\0Run the Setup.exe program first.\0"%s\\engine.exe" -x\0notengine2.exe\0' + '\0other.exe\0'.encode('utf-16le') + b'\0old_patch.exe\0uninstall.exe\0inno.exe\0missing.exe\0'
        exe = self.put('Game.exe', fix.program(more=words + b'game.exe\0'))
        for name in ('setup.exe', 'bin/engine.exe', 'bin/deep/engine.exe', 'engine2.exe', 'Other.exe', 'old_patch.exe', 'uninstall.exe', 'never_named.exe'):
            self.put(name, fix.program())
        self.put('inno.exe', fix.inno())         # an installer is no part of a game
        self.assertEqual(nearby_programs.named(exe, str(self.root)), [('part', 'bin/engine.exe'), ('part', 'Other.exe'), ('setup', 'setup.exe')])

    def test_setups_by_their_names(self):
        exe = self.put('bin/Game.exe', fix.program())
        for name in ('bin/GameConfig.exe', 'bin/Options.exe', 'bin/engine.exe', 'bin/uninstall_config.exe', 'config.exe'):
            self.put(name, fix.program())
        self.put('bin/setup.exe', fix.inno())
        self.put('bin/settings.exe', b'text')
        self.assertEqual(nearby_programs.setups(exe, str(self.root)), [('setup', 'bin/GameConfig.exe'), ('setup', 'bin/Options.exe')])

    def test_each_gets_a_title(self):
        self.put('Game.exe', fix.program())
        for name in ('One.exe', 'Two.exe'):
            self.put(name, fix.program())
        recipe = {'program': {'path': 'Game.exe'}}
        found = more_programs.newly(recipe, str(self.root), [('setup', 'One.exe'), ('setup', 'Two.exe'), ('part', 'Game.exe')], lambda path: True)
        self.assertEqual([p['title'] for p, _ in found], ['Set up', 'Set up (Two)'])
        self.assertEqual(more_programs.problems([p for p, _ in found], 'Game.exe', lambda p: make_game.relative_pattern(p, glob=False)), [])


class PlayerFiles(Case):
    def test_into_the_app(self):
        """As the installer of Rigs of Rods leaves them: an archive that it hands to 7-Zip, and files with a place of their own."""
        self.put('out/app/bin/Game.exe', b'MZ')
        self.put('out/userdocs/My Game/a.txt', b'its own')
        self.put('unpacked/cache/empty')
        self.put('unpacked/a.txt', b'of the archive')
        app = str(self.root / 'out/app')
        player_files.gather(str(self.root / 'out'), app, [(str(self.root / 'unpacked'), 'userdocs', 'My Game')])
        resources = self.root / 'Resources'
        self.assertTrue(player_files.carry(os.path.join(app, 'bin'), str(resources)))    # the game is a folder deeper
        there = {str(p.relative_to(resources)): p.read_bytes() for p in resources.rglob('*') if p.is_file()}
        self.assertEqual(there, {'player/Documents/My Game/a.txt': b'its own', 'player/Documents/My Game/cache/empty': b''})
        self.assertFalse(player_files.carry(str(self.root), str(resources)))

    def test_not_in_the_game_s_own_copy(self):
        self.put('Game.exe', b'MZ'), self.put(f'{player_files.PLACE}/Documents/a.txt')
        import recipe_files
        self.assertEqual([rel for rel in recipe_files.game_files({'title': 'Demo', 'program': {'path': 'Game.exe'}, 'files': ['*']}, str(self.root)) if 'player' in str(rel)], [])


class Asks(Case):
    """A game that wants its setup program first, from its files to its app. The converter, the compiler and the trial are stand-ins."""
    def setUp(self):
        super().setUp()
        self.exe = self.put('copy/Game.exe', fix.program(more=b'\0Set it up first.\0'))
        for name in ('libraries/a.dylib', 'rr95data/a', 'licences/a'):
            self.put(f'parts/{name}')
        self.runner = self.put('parts/runner', b'MZ' + more_programs.LIBRARY)
        self.recipe = {'id': 'demo', 'title': 'Demo', 'program': {'path': 'Game.exe', 'sha256': '0' * 64, 'version': '1'}, 'files': ['*']}
        self.said, self.made, self.modules, self.setup_works = [], [], [], True

    def try_out(self, recipe, runner, work):
        problem = make_game.Problem('Demo asks something first.', 'It says "Demo: Set it up first." and offers OK.')
        problem.asks = True
        raise problem

    def make_code(self, recipe, exe, folder, modules, look, without=(), name='libgame.dylib'):
        self.made.append(os.path.basename(exe))
        self.modules.append([os.path.basename(m) for m in modules])
        if 'Bad.dll' in self.modules[-1]:
            raise make_game.Problem('Homeport cannot convert Bad.dll.')
        path = os.path.join(folder, name)
        pathlib.Path(path).write_bytes(b'code')
        return path

    def make(self, support=None):
        work = self.root / 'work'
        work.mkdir()
        with mock.patch.multiple(make_game, HERE=str(self.root / 'parts'), findings=lambda path: [], say=lambda **what: self.said.append(what), make_code=self.make_code, make_icon=lambda *a: None,
                                 try_out=self.try_out, bundled=lambda *a: self.runner, run=lambda *a, **k: None, sign=lambda *a: None, find_tool=lambda name: name,
                                 capture=lambda command, *more: (0, '[]', False)), \
                mock.patch.object(trial, 'starts', lambda runner, capture: self.setup_works), mock.patch('replacing.mark', lambda here: {}):
            return make_game.make_app(self.recipe, str(self.root / 'copy'), self.exe, str(work), support=support)

    def test_the_setup_comes_along(self):
        self.put('copy/DemoConfig.exe', fix.program())
        app = pathlib.Path(self.make())
        self.assertEqual(self.made, ['Game.exe', 'DemoConfig.exe'])
        with open(app / 'Contents/Info.plist', 'rb') as f:
            self.assertEqual(plistlib.load(f)['HomeportSetUp'], [{'title': 'Set up', 'runner': 'demo-1'}])
        self.assertEqual((app / 'Contents/Resources/programs.txt').read_text(), 'game\tdemo\tGame.exe\nsetup\tdemo-1\tDemoConfig.exe\n')
        self.assertIn('wants to be set up first: use "Set up"', self.said[-1]['warning'])
        self.assertFalse((app / 'Contents/Resources/picture.png').exists())

    def test_made_again_with_what_play_found(self):
        self.put('copy/DemoConfig.exe', fix.program())
        for name, tries in (('One.dll', [['One.dll']]), ('Bad.dll', [['Bad.dll'], []])):
            data = fix.program(dll=True) + name.encode()
            sha = found_modules.hashlib.sha256(data).hexdigest()
            self.put(f'support{name}/demo/not converted/{sha}.dll', data)
            self.put(f'support{name}/demo/not converted/list.txt', f'{sha} /x/{name}\n'.encode())
            self.modules, self.recipe = [], {k: v for k, v in self.recipe.items() if k != 'programs'}
            self.make(str(self.root / f'support{name}'))
            self.assertEqual(self.modules[:-1], tries)      # the last is the setup program
            (self.root / 'work').rename(self.root / f'work{name}')

    def test_without_one_it_stays_a_problem(self):
        with self.assertRaisesRegex(make_game.Problem, 'asks something first'):
            self.make()

    def test_one_that_does_not_start_is_no_help(self):
        self.put('copy/DemoConfig.exe', fix.program())
        self.setup_works = False
        with self.assertRaisesRegex(make_game.Problem, 'asks something first'):
            self.make()


class SincePlay(Case):
    def test_what_the_player_s_own_game_lacked(self):
        """A plug-in that was picked while playing, and a program behind a menu, for making the game again."""
        data = b'MZ a plug-in'
        sha = found_modules.hashlib.sha256(data).hexdigest()
        self.put(f'support/demo/not converted/{sha}.dll', data)
        self.put('support/demo/not converted/list.txt', f'{sha} /x/plugins/One.dll\n'.encode())
        self.put('support/demo/not converted/programs.txt', f'helper\t{self.root}/support/demo/game/bin/chat.exe\n'.encode())
        self.put('support/demo/game/bin/chat.exe')
        support, work = str(self.root / 'support'), str(self.root / 'work')
        play = found_modules.Play(support, 'demo')
        self.assertEqual(([os.path.basename(m) for m in play.modules(work, [])], play.programs()), (['One.dll'], [('helper', 'bin/chat.exe')]))
        self.assertEqual(play.modules(work, [], lambda path: False), [])
        nobody = found_modules.Play(None, 'demo')
        self.assertEqual((nobody.modules(work, []), nobody.programs()), ([], []))


if __name__ == '__main__':
    unittest.main()
