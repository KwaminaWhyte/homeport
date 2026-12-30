"""Why a converted program ended before its time is in the output that Homeport reads, also when the program sent its own
error output to a file, wrote to an output that it does not have, or only gave an exit code.

    test_ends.py <windows-ends>"""
import os, subprocess, sys, tempfile, unittest

PROGRAM = os.path.abspath(sys.argv.pop(1))


def run(way):
    with tempfile.TemporaryDirectory() as home:
        os.makedirs(os.path.join(home, 'Library/Application Support'))
        env = {'HOME': home, 'PATH': '/usr/bin:/bin', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy'}
        done = subprocess.run([PROGRAM, '--clock', 'virtual', '--answer', '0:Sorry=OK', way], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=50)
        return done.returncode, done.stdout


class Ends(unittest.TestCase):
    def test_what_it_wrote_to_an_output_that_it_does_not_have(self):
        code, said = run('write-file')
        self.assertEqual(code, 2, said)
        self.assertTrue(said.endswith('a line that is too old to matter\npanic: there is no picture\nconverted program ended with exit code 2\n'), said)
        self.assertLess(len(said), 2500)    # the end of it
        code, said = run('write-console')
        self.assertEqual(code, 4, said)
        self.assertIn('no level ? here\nconverted program ended with exit code 4\n', said)

    def test_the_exit_code_of_its_library(self):
        code, said = run('library-exit')
        self.assertEqual(code, 5, said)
        self.assertEqual(said.count('converted program ended with exit code 5\n'), 1, said)

    def test_its_error_output_goes_to_a_file(self):
        code, said = run('box')
        self.assertEqual(code, 6, said)
        self.assertIn('message "Sorry": This game needs a joystick.\n', said)
        self.assertIn('converted program ended with exit code 6\n', said)
        code, said = run('null')
        self.assertEqual(code, 70, said)
        self.assertIn('converted program stopped: it called 0x0, which is neither its own code nor a call the bridge knows', said)
        self.assertRegex(said, r'It had asked for these, which are not there: no_such_call, nowhere')

    def test_a_program_that_ends_well_says_nothing_of_it(self):
        code, said = run('fine')
        self.assertEqual(code, 0, said)
        self.assertNotIn('converted program', said)


if __name__ == '__main__':
    unittest.main()
