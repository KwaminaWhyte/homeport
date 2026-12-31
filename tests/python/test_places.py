"""Where a 64-bit game saves outside its own folder is written down for Homeport's Saves tab.

    test_places.py <windows64-places>"""
import os, subprocess, sys, tempfile, unittest

PROGRAM = os.path.abspath(sys.argv.pop(1))


class Places(unittest.TestCase):
    def test_folders_in_documents_and_in_local_low(self):
        with tempfile.TemporaryDirectory() as home:
            support = os.path.join(home, 'Library/Application Support')
            os.makedirs(support)
            env = {'HOME': home, 'PATH': '/usr/bin:/bin', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy', 'RR95_DEBUG_OUTPUT': '1'}
            for turn in range(2):       # the second time the folders are there already
                done = subprocess.run([PROGRAM, '--clock', 'virtual'], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=50)
                self.assertEqual(done.returncode, 0, done.stdout)
            with open(os.path.join(support, os.path.basename(PROGRAM), 'kit-places.txt'), encoding='utf-8') as f:
                lines = f.read().splitlines()
            self.assertEqual([line for line in lines if line.startswith('folder')], [
                'folder\tLibrary/Application Support/A Company', 'folder\tLibrary/Application Support/A Company/A Game', 'folder\tDocuments/My Games/Another G\u00e4me'])
            with open(os.path.join(support, 'A Company/A Game/user1.dat')) as f:
                self.assertEqual(f.read(), 'saved')


if __name__ == '__main__':
    unittest.main()
