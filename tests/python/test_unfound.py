#!/usr/bin/env python3
"""A converted program writes down the places that the converter did not find, and Homeport takes those that are in the program's file.

    test_unfound.py <windows-unfound or windows64-unfound> <its unfound.exe>"""
import os, subprocess, sys, tempfile, unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'app'))
import found_modules

PROGRAM, EXE = (os.path.abspath(sys.argv.pop(1)) for _ in range(2))


class Unfound(unittest.TestCase):
    def test_its_place_is_written_down(self):
        with tempfile.TemporaryDirectory() as home:
            os.makedirs(os.path.join(home, 'Library/Application Support'))
            env = {'HOME': home, 'PATH': '/usr/bin:/bin', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy'}
            for _ in range(2):      # the second time it is known
                done = subprocess.run([PROGRAM], env=env, capture_output=True, text=True, timeout=50)
                self.assertEqual(done.returncode, 0, done.stderr)
            kept = os.path.join(home, 'Library/Application Support', os.path.basename(PROGRAM), 'not converted')
            lines = found_modules.lines_of(kept, 'starts.txt')
            self.assertEqual(len(lines), 1, done.stderr)
            self.assertEqual(found_modules.Starts({}, EXE).new(kept), [lines[0].split()[0]])


if __name__ == '__main__':
    unittest.main()
