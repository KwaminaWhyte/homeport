"""The plug-ins of a Unity game: those that its managed code names are converted with it, and it does without one that it stops in."""
import os, sys, tempfile, unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../..')
sys.path[:0] = [os.path.join(ROOT, 'app'), os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert/translate')]
import found_modules, unity


class Plugins(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = folder.name
        for name, content in (('Game.exe', b'MZ'), ('UnityPlayer.dll', b'MZ'), ('MonoBleedingEdge/a', b''),
                              ('Game_Data/Managed/Code.dll', b'x\0Pads.DLL\0Voice\0NotVoice2\0steam_api64\0'), ('Game_Data/Managed/Other.dll', b'\0Old\0'),
                              *((f'Game_Data/Plugins/x86_64/{name}.dll', name.encode()) for name in ('Pads', 'Voice', 'Voice2', 'steam_api64', 'lib_burst_generated')),
                              ('Game_Data/Plugins/Old.dll', b'old'), ('Game_Data/Plugins/Pads.dll', b'for 32 bits')):
            os.makedirs(os.path.dirname(os.path.join(self.root, name)), exist_ok=True)
            with open(os.path.join(self.root, name), 'wb') as f:
                f.write(content)
        self.exe = os.path.join(self.root, 'Game.exe')

    def plugins(self):
        return unity.plugins(self.root, self.exe)

    def test_those_that_are_named_whole(self):
        self.assertEqual([os.path.relpath(p, os.path.join(self.root, 'Game_Data/Plugins')) for p in self.plugins()],
                         ['x86_64/Pads.dll', 'x86_64/Voice.dll', 'x86_64/lib_burst_generated.dll', 'Old.dll'])

    def test_a_game_of_another_kind_has_none(self):
        os.remove(os.path.join(self.root, 'UnityPlayer.dll'))
        self.assertEqual(self.plugins(), [])

    def test_they_are_modules_that_nobody_asked_for(self):
        play, pads = found_modules.Play(None, 'game', self.plugins()), self.plugins()[0]
        self.assertEqual(play.modules(self.root, [pads], lambda path: 'Old' not in path), self.plugins()[1:3])

    def test_one_that_the_game_stopped_in_stays_out(self):
        kept = os.path.join(self.root, 'support/game/not converted')
        os.makedirs(kept)
        with open(os.path.join(kept, 'left-out.txt'), 'w') as f:
            f.write(found_modules.digest(self.plugins()[1]) + '\n')
        play = found_modules.Play(os.path.join(self.root, 'support'), 'game', self.plugins())
        self.assertEqual(play.modules(self.root, []), [self.plugins()[0], *self.plugins()[2:]])


if __name__ == '__main__':
    unittest.main()
