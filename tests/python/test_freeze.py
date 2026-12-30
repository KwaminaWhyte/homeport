"""A converted program that stands still gets one report in its log: what its main thread is in and what each of its threads
waits for. It still ends as it would have, and on a virtual clock nothing is written.

    test_freeze.py <windows-freeze> <windows-freeze_spin>"""
import os, re, subprocess, sys, tempfile, unittest

PROGRAM, SPINS = (os.path.abspath(sys.argv.pop(1)) for _ in range(2))


def run(*options, program=PROGRAM):
    with tempfile.TemporaryDirectory() as home:
        os.makedirs(os.path.join(home, 'Library/Application Support'))
        env = {'HOME': home, 'PATH': '/usr/bin:/bin', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy'}
        done = subprocess.run([program, *options], env=env, capture_output=True, text=True, timeout=50)
        log = os.path.join(home, 'Library/Application Support', os.path.basename(program), 'kit-log.txt')
        if not os.path.exists(log):
            return done.returncode, None
        with open(log, encoding='utf-8') as f:
            return done.returncode, f.read()


class Freeze(unittest.TestCase):
    def test_one_report_that_says_who_waits_for_what(self):
        code, log = run()
        self.assertEqual(code, 0)
        entries = re.findall(r'^== \d{4}-\d\d-\d\d \d\d:\d\d:\d\d (.*)$', log, re.M)
        self.assertEqual(len(entries), 2, log)
        self.assertRegex(entries[0], r'^no answer for 1[01] seconds$')
        self.assertRegex(entries[1], r'^answers again after 1[1-4] seconds$')
        self.assertIn('It may only be loading', log)
        if 'windows64' in PROGRAM: # its addresses do not fit into 32 bits
            self.assertRegex(log, r'waits for the lock at 0x[0-9a-f]{9,12},')
        self.assertIn('The main thread is', log)
        named = ('(?: "the player")', '(?: "the loader")') if 'windows64' in PROGRAM else ('', '')
        main = re.search(rf'thread 0x104{named[0]} waits for the lock at 0x[0-9a-f]+, which thread 0x([0-9a-f]+) holds \(for [\d.]+ seconds so far, asked for at 0x[0-9a-f]+\)', log)
        self.assertTrue(main, log)
        self.assertRegex(log, rf'thread 0x{main[1]}{named[1]} waits for event 0x[0-9a-f]+ to be set, at most 12000 ms')
        self.assertRegex(log, r'thread 0x[0-9a-f]+ is held until the game lets it go on')
        self.assertNotIn(os.path.expanduser('~'), log)

    def test_a_program_that_goes_round_and_round_has_the_turn(self):
        code, log = run(program=SPINS)
        self.assertEqual(code, 0)
        self.assertRegex(log, r'no answer for 1[01] seconds\n')
        self.assertRegex(log, r'thread 0x104 has the turn')
        self.assertRegex(log, r'thread 0x[0-9a-f]+ waits for its sleep to end, at most 12000 ms')

    def test_nothing_on_a_virtual_clock(self):
        self.assertEqual(run('--clock', 'virtual'), (0, None))


if __name__ == '__main__':
    unittest.main()
