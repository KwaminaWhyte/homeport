"""The player's switch "no network for this game" keeps a converted program from every other computer, and only the switch does.

    test_no_network.py <windows-no_network or windows64-no_network>

Nothing here sends anything: see tests/windows/no_network.h."""
import os, subprocess, sys, tempfile, unittest

PROGRAM = os.path.abspath(sys.argv.pop(1))
NAME = os.path.basename(PROGRAM)


def run(expected, settings):
    with tempfile.TemporaryDirectory() as home:
        own = os.path.join(home, 'Library/Application Support', NAME)
        os.makedirs(own)
        if settings is not None:
            with open(os.path.join(own, 'kit-settings.txt'), 'w') as f:
                f.write(settings)
        env = {'HOME': home, 'PATH': '/usr/bin:/bin', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy', 'RR95_DEBUG_OUTPUT': '1'}
        done = subprocess.run([PROGRAM, '--clock', 'real', expected], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=50)
        return done.returncode, done.stdout


class NoNetwork(unittest.TestCase):
    def test_switched_off(self):
        code, said = run('off', 'screen\twindow\nnetwork\t0\nvolume\t100\n')
        self.assertEqual(code, 0, said)
        self.assertEqual(said.count('ok      '), 9, said)

    def test_as_on_windows(self):
        for settings in (None, 'screen\twindow\n', 'network\t0\nnetwork\t1\n'):
            code, said = run('on', settings)
            self.assertEqual(code, 0, said)
            self.assertRegex(said, 'can be reached|SKIPPED')


if __name__ == '__main__':
    unittest.main()
