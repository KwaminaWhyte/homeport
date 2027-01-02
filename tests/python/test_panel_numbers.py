"""The panel over a game: programs that draw a known number of times run with `rate 2`, hidden, and what the panel would show is read from
KIT_TRACE. The same programs without that setting count nothing.

test_panel_numbers.py <program>=<draw calls a frame> ...
"""
import os
import re
import subprocess
import sys
import tempfile
import unittest

LINE = re.compile(r' numbers ([\d.]+) a second, .*busiest thread (-?\d+)%; graphics (-?[\d.]+) ms, (-?\d+)% of (-?\d+)%, (-?\d+) MB; memory (\d+) of (\d+) MB in use of (\d+); '
                  r'.* (\d+) draws, (\d+) passes, (\d+) pipelines and (\d+) to make')
PROGRAMS = []


def start(program, rate, home):
    name = os.path.basename(program)
    own = os.path.join(home, 'Library/Application Support', name)
    os.makedirs(own)
    with open(os.path.join(own, 'kit-settings.txt'), 'w') as f:
        f.write(f'rate\t{rate}\n')
    trace = os.path.join(home, 'trace.txt')
    more = {'HOME': home, 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy', 'KIT_TRACE': trace}
    return subprocess.Popen([program, '--quit', '4000'], env={**os.environ, **more}, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, cwd=home), trace


class PanelNumbers(unittest.TestCase):
    def test_what_it_says(self):
        with tempfile.TemporaryDirectory() as folder:
            runs = []
            for n, (program, draws) in enumerate(PROGRAMS):
                for rate in (2, 1):
                    home = os.path.join(folder, f'{n}-{rate}')
                    runs.append((program, draws, rate, *start(program, rate, home)))
            for program, draws, rate, process, trace in runs:
                with self.subTest(program=os.path.basename(program), rate=rate):
                    _, said = process.communicate(timeout=40)
                    self.assertEqual(process.returncode, 0, said.decode(errors='replace'))
                    with open(trace) as f:
                        lines = [m.groups() for m in map(LINE.search, f) if m]
                    if rate == 1:
                        self.assertEqual(lines, [])
                        continue
                    self.assertGreaterEqual(len(lines), 3)
                    rate_shown, _, ms, game, mac, _, own, used, memory, drawn, passes, pipelines, to_make = map(float, lines[-1])
                    self.assertGreater(rate_shown, 5)
                    self.assertEqual(drawn, draws)
                    self.assertGreaterEqual(passes, 1)
                    self.assertGreaterEqual(pipelines, 1)
                    self.assertEqual(to_make, 0)
                    self.assertTrue(0 < own < memory and 0 < used < memory, lines[-1])
                    self.assertGreater(max(float(line[2]) for line in lines), 0)  # the time of the graphics chip
                    self.assertTrue(0 <= game <= 100 and 0 <= mac <= 100, lines[-1])


if __name__ == '__main__':
    PROGRAMS = [(program, int(draws)) for program, draws in (argument.rsplit('=', 1) for argument in sys.argv[1:])]
    unittest.main(argv=sys.argv[:1])
