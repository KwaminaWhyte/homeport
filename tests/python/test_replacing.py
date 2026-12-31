"""A new app takes the place of an older one whole or not at all, and so do the game's files in the player's copy."""
import os, plistlib, shutil, subprocess, sys, tempfile, unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../app'))
import make_game, replacing


def tree(root):
    out = {}
    for folder, _, names in os.walk(root):
        for name in names:
            path = os.path.join(folder, name)
            with open(path, 'rb') as f:
                out[os.path.relpath(path, root)] = f.read()
    return out


class Replacing(unittest.TestCase):
    def setUp(self):
        self.base = os.path.realpath(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.base, True)
        self.apps, self.support = os.path.join(self.base, 'Apps'), os.path.join(self.base, 'Support')
        make_game.put(self.app('one', {'level.dat': 'v1', 'old.dat': 'gone soon', 'world.sav': 'template'}), self.apps, 'demo', self.support)
        self.place = os.path.join(self.support, 'demo')
        shutil.copytree(os.path.join(self.apps, 'Demo.app/Contents/Resources/game'), os.path.join(self.place, 'game'))
        for name, text in {'game/world.sav': 'PLAYER', 'game/new.sav': 'mine', 'registry.txt': 'score', 'kit-settings.txt': 'volume\t5'}.items():
            with open(os.path.join(self.place, name), 'w') as f:
                f.write(text)
        self.new = self.app('two', {'level.dat': 'v2', 'fresh.dat': 'new', 'world.sav': 'template'})
        self.before = tree(self.apps), tree(self.support)

    def app(self, where, files):
        app = os.path.join(self.base, where, 'Demo.app')
        for name, text in files.items():
            path = os.path.join(app, 'Contents/Resources/game', name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'w') as f:
                f.write(text)
        make_game.write_manifest(os.path.join(app, 'Contents/Resources/game'), os.path.join(app, 'Contents/Resources', make_game.MANIFEST))
        with open(os.path.join(app, 'Contents/Info.plist'), 'wb') as f:
            plistlib.dump({make_game.MARK: 'demo', 'made': where}, f)
        return app

    def as_it_was(self):
        self.assertEqual((tree(self.apps), tree(self.support)), self.before)
        self.assertEqual((os.listdir(self.apps), sorted(os.listdir(self.place))), (['Demo.app'], ['.homeport-game.json', 'game', 'kit-settings.txt', 'registry.txt']))

    def test_it_replaces_and_keeps_saves_and_settings(self):
        make_game.put(self.new, self.apps, 'demo', self.support)
        with open(os.path.join(self.apps, 'Demo.app/Contents/Info.plist'), 'rb') as f:
            self.assertEqual(plistlib.load(f)['made'], 'two')
        now = {k: v.decode() for k, v in tree(self.place).items() if k != make_game.SUPPORT_MANIFEST}
        self.assertEqual(now, {'game/level.dat': 'v2', 'game/fresh.dat': 'new', 'game/world.sav': 'PLAYER', 'game/new.sav': 'mine', 'registry.txt': 'score', 'kit-settings.txt': 'volume\t5'})
        self.assertEqual(os.listdir(self.apps), ['Demo.app'])

    def test_a_failure_at_any_step_changes_nothing(self):
        real, swap = make_game.run, replacing.change_places
        full = OSError(28, 'No space left on device')
        for at in range(1, 4): # the app, the game's files, their list
            count = [0]
            def cp(*command, **options):
                count[0] += 1
                if count[0] == at:
                    raise full
                return real(*command, **options)
            with self.subTest(copy=at), mock.patch.object(make_game, 'run', cp), self.assertRaises(OSError):
                make_game.put(self.new, self.apps, 'demo', self.support)
            self.as_it_was()
        with mock.patch.object(make_game, 'refresh_support', side_effect=full), self.assertRaises(OSError):
            make_game.put(self.new, self.apps, 'demo', self.support)
        self.as_it_was()
        for at in range(1, 4): # the files, their list, the app
            count = [0]
            def change(a, b):
                count[0] += 1
                if count[0] == at:
                    raise KeyboardInterrupt # the player pressed Stop
                swap(a, b)
            with self.subTest(change=at), mock.patch.object(replacing, 'change_places', change), self.assertRaises(KeyboardInterrupt):
                make_game.put(self.new, self.apps, 'demo', self.support)
            self.as_it_was()

    def test_an_open_game_is_left_alone(self):
        program = os.path.join(self.apps, 'Demo.app/Contents/MacOS/demo')
        os.makedirs(os.path.dirname(program))
        subprocess.run(['cc', '-x', 'c', '-o', program, '-'], input=b'#include <unistd.h>\nint main(void) { return sleep(60); }', check=True) # macOS ends copies of its own programs
        self.before = tree(self.apps), tree(self.support)
        run = subprocess.Popen([program])
        try:
            self.assertTrue(replacing.is_open(os.path.join(self.apps, 'Demo.app')))
            with self.assertRaises(make_game.Problem) as caught:
                make_game.put(self.new, self.apps, 'demo', self.support)
            self.assertEqual(str(caught.exception), 'Demo is open.')
            self.as_it_was()
        finally:
            run.kill()
            run.wait()
        self.assertFalse(replacing.is_open(os.path.join(self.apps, 'Demo.app')))

    def test_folders_change_places_without_the_one_step_too(self):
        a, b = os.path.join(self.base, 'one'), os.path.join(self.base, 'two')
        before = tree(a), tree(b)
        with mock.patch.object(replacing, 'SWAP', 0x8000): # no such option
            replacing.change_places(a, b)
        self.assertEqual((tree(b), tree(a)), before)
        replacing.change_places(a, b)
        self.assertEqual((tree(a), tree(b)), before)

    def test_the_mark(self):
        self.assertEqual(replacing.mark(self.base), {})
        with open(os.path.join(self.base, 'version'), 'w') as f:
            f.write('2026-12-29 0123456789abcdef\n')
        self.assertEqual(replacing.mark(self.base), {'HomeportParts': '2026-12-29 0123456789abcdef'})

    def test_a_full_disk_is_named(self):
        with self.assertRaises(OSError) as caught:
            make_game.run('/bin/sh', '-c', 'echo "cp: a: No space left on device"; exit 1')
        self.assertEqual(caught.exception.errno, 28)


class MarkTests(unittest.TestCase):
    def test_only_homeport_s_own_apps_are_replaced(self):
        with tempfile.TemporaryDirectory() as folder:
            app = os.path.join(folder, 'Demo.app')
            os.makedirs(os.path.join(app, 'Contents'))
            self.assertFalse(replacing.is_marked(app, 'Mark'))
            for content, ours in ((plistlib.dumps({'Mark': 'demo'}), True), (plistlib.dumps({'Other': 1}), False), (b'no list', False)):
                with open(os.path.join(app, 'Contents/Info.plist'), 'wb') as f:
                    f.write(content)
                self.assertEqual(replacing.is_marked(app, 'Mark'), ours)


if __name__ == '__main__':
    unittest.main()
