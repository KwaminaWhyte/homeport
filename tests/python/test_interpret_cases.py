#!/usr/bin/env python3
"""What the interpreter does for MMX, SSE and the x87 is what the converter does: its files are made from the converter's text."""
import os, subprocess, sys, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


class Cases(unittest.TestCase):
    def test_they_are_up_to_date(self):
        done = subprocess.run([sys.executable, '-B', os.path.join(ROOT, 'convert', 'runtime', 'interpret_cases.py'), '--check'], capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, done.stdout + done.stderr)


if __name__ == '__main__':
    unittest.main()
