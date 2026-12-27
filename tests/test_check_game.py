#!/usr/bin/env python3
"""What Homeport says about copies of games, from made-up files. Nothing is run."""
import os, sys, tempfile, unittest, zipfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'app'))
import check_game

GOOD = [{'kind': 'processor', 'what': '32-bit x86', 'state': 'works', 'more': ''}, {'kind': 'graphics', 'what': 'DirectDraw', 'state': 'partly', 'more': ''}]


class Checks(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root, self.work = os.path.join(self.folder.name, 'copy'), os.path.join(self.folder.name, 'work')
        os.makedirs(self.work)

    def tearDown(self):
        self.folder.cleanup()

    def copy(self, **files):
        for name, data in files.pop('files', {}).items():
            path = os.path.join(self.root, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'wb') as f:
                f.write(data)
        return self.root

    def examine(self, place, found=GOOD, listed=lambda path: None):
        self.seen = []
        return check_game.examine(place, self.work, lambda path: self.seen.append(path) or found, listed)

    def test_the_game_and_not_its_helpers(self):
        r = self.examine(self.copy(files={'unins000.exe': b'MZ' * 900, 'redist/vcredist_x86.exe': b'MZ' * 900, 'bin/Game.exe': b'MZ' * 500, 'GameLauncher.exe': b'MZ' * 50}))
        self.assertEqual((r['verdict'], [p['name'] for p in r['programs']]), ('maybe', ['Game.exe']))
        self.assertEqual(r['programs'][0]['machine'], '32-bit x86')

    def test_on_the_list(self):
        place = self.copy(files={'Game.exe': b'MZ'})
        r = self.examine(place, listed=lambda path: ('game', 'Game', True))
        self.assertEqual((r['verdict'], r['game']), ('listed', 'game'))
        r = self.examine(place, listed=lambda path: ('game', 'Game', False))
        self.assertEqual((r['verdict'], r['game']), ('version', 'game'))

    def test_what_stands_in_the_way(self):
        place = self.copy(files={'Game.exe': b'MZ'})
        add = lambda **f: GOOD + [dict({'more': ''}, **f)]
        self.assertEqual(self.examine(place, add(kind='graphics', what='OpenGL', state='missing'))['verdict'], 'work')
        locked = self.examine(place, add(kind='protection', what='SecuROM', state='never') + add(kind='graphics', what='OpenGL', state='missing'))
        self.assertEqual(locked['verdict'], 'never')
        self.assertIn('SecuROM', locked['advice'][0])
        wide = self.examine(place, [{'kind': 'processor', 'what': '64-bit x86', 'state': 'missing', 'more': ''}])
        self.assertEqual((wide['verdict'], wide['title']), ('work', 'It is a 64-bit x86 program'))
        dos = self.examine(place, [{'kind': 'processor', 'what': '32-bit DOS program', 'state': 'missing', 'more': ''}])
        self.assertIn('DOSBox', dos['advice'][0])

    def test_packages(self):
        for data, word in ((b'Rar!\x1a\x07\x01\0', 'RAR'), (b'7z\xbc\xaf\x27\x1c', '7-Zip'), (b'ArC\x01', 'FreeArc'), (b'\0' * 0x8001 + b'CD001', 'disc')):
            place = os.path.join(self.folder.name, 'thing.bin')
            with open(place, 'wb') as f:
                f.write(data)
            r = self.examine(place)
            self.assertEqual(r['verdict'], 'unpack')
            self.assertIn(word, r['title'])
        r = self.examine(self.copy(files={'setup_game_1.0.exe': b'MZ' + b'\0' * 100 + b'Inno Setup Setup Data'}))
        self.assertEqual((r['verdict'], r['programs'], self.seen), ('unpack', [], []))
        self.assertIn('Inno Setup', r['title'])

    def test_repack(self):
        r = self.examine(self.copy(files={'Step 1 - Disable Defender.exe': b'MZ', 'Step 2 - Setup.rar': b'Rar!\x1a\x07', 'Password.txt': b'x'}))
        self.assertEqual((r['verdict'], r['title']), ('unpack', 'This is a repack, not the game'))
        self.assertIn('Do not run', r['advice'][0])

    def test_a_zip_is_looked_into_without_unpacking_it(self):
        place = os.path.join(self.folder.name, 'game.zip')
        with zipfile.ZipFile(place, 'w') as z:
            z.writestr('Game/Game.exe', b'MZ game')
            z.writestr('Game/data.pck', b'x' * 1000)
            z.writestr('../outside.exe', b'MZ out')
        r = self.examine(place)
        self.assertEqual(r['verdict'], 'maybe')
        self.assertEqual(os.path.getsize(os.path.join(self.work, 'look/Game/data.pck')), 0)
        self.assertFalse(os.path.exists(os.path.join(self.work, 'outside.exe')))

    def test_nothing(self):
        self.assertEqual(self.examine(self.copy(files={'notes.txt': b'hello'}))['verdict'], 'nothing')
        os.makedirs(os.path.join(self.root, 'empty'))
        self.assertEqual(self.examine(os.path.join(self.root, 'empty'))['verdict'], 'nothing')


if __name__ == '__main__':
    unittest.main()
