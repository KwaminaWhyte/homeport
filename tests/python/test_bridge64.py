#!/usr/bin/env python3
"""The 64-bit bridge has every call on the list of typical imports, and looks into each of its tables."""
import glob, os, re, sys, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert', 'translate')]
import convert64


def read(path):
    with open(path, encoding='utf-8') as f: return f.read()


class Bridge64(unittest.TestCase):
    def test_typical_imports(self):
        listed = [n for line in read(f'{ROOT}/tests/windows64/runtime_imports.txt').splitlines() if not line.startswith('#') for n in line.split()]
        self.assertGreater(len(listed), 700)
        self.assertEqual(sorted(set(listed) - convert64.bridge_names()), [])

    def test_every_table_is_used(self):
        made = {name for path in glob.glob(f'{ROOT}/convert/*64/*.cpp') for name in re.findall(r'^BRIDGE_TABLE64\((\w+)\)', read(path), re.M)}
        core = read(f'{ROOT}/convert/bridge64/bridge64_core.cpp')
        used = set(re.findall(r'\bX\((\w+)\)', core[core.index('#define TABLES64'):core.index('#define DECLARE')]))
        self.assertEqual(made ^ used, set())


if __name__ == '__main__':
    unittest.main()
