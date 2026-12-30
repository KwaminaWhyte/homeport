#!/usr/bin/env python3
"""The 64-bit bridge has every call on the list of typical imports, and looks into each of its tables."""
import glob, os, re, sys, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert', 'translate')]
import bridge_lists
import convert64

KINDS_64 = {f'{kind}64' for kind in 'CALL OWN RAW DATA CLOCK SAME FORM FORMRAW ABSENT REPLY BOTH BOTHRAW KIND NUMBER PLAIN DIGITS CLASS NONE SPAWN'.split()} | {'NUMBERED', 'MATH1', 'MATH2'}
# What starts with CRT_ is read by one pattern. The others in the 32-bit tables name methods of interfaces, which no program asks for by name.
KINDS_32 = {'CALL', 'OWN', 'BUFFERS', 'ABSENT', 'MATH', 'NUMBERED', 'SPAWN', 'CRT'}
METHODS_32 = {'METHOD', 'OWN_METHOD', 'MEMORY_METHOD', 'UNKNOWN', 'UNSUPPORTED', 'SHARED', 'SHARED_OWN', 'TABLE', 'EFFECT', 'FORMATS', 'DRAWING_2_3', 'DRAWING_3_7', 'DRAW_METHODS',
              'DRAW_METHODS_4', 'SURFACE_METHODS', 'SURFACE_METHODS_2', 'SURFACE_METHODS_4', 'VERTEX_BUFFER_METHODS', 'VIEWPORT_METHODS',
              'OBJECT_METHODS', 'IN_PLACE_METHODS', 'BROWSER_METHODS', 'DOCUMENT_METHODS', 'UNKNOWN_OF'}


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

    def kinds(self, folders, head):
        """The macros that the tables name their calls with."""
        found = set()
        for path in (p for folder in folders for p in glob.glob(f'{ROOT}/convert/{folder}/*.cpp')):
            for table in re.findall(rf'^{head}\(\w+\)\s*\{{(.*?)^\}};', re.sub(r'//[^\n]*|/\*.*?\*/', '', read(path), flags=re.S), re.M | re.S):
                found |= set(re.findall(r'(?:^|,)\s*([A-Z][A-Z0-9_]+)\(', table, re.M))
        return found

    def test_every_kind_of_entry_is_read(self):
        """A new kind must be taught to bridge_names or names_in, or Homeport tells players that a call is missing which is there. Then it goes here."""
        self.assertEqual(self.kinds(['bridge64', 'runtime64'], 'BRIDGE_TABLE64') - KINDS_64, set())
        self.assertEqual({k for k in self.kinds(['bridge', 'runtime', 'shaders'], 'BRIDGE_TABLE') if not k.startswith('CRT_')} - KINDS_32 - METHODS_32, set())

    def test_calls_that_were_once_told_to_be_missing(self):
        for names in convert64.bridge_names(), bridge_lists.bridge_calls():
            self.assertLessEqual({'_spawnl', '_wspawnv', '_execvp', '_wexecvpe', 'InsertMenuItemW', 'D3DXMatrixMultiply', 'D3DXColorAdd'}, names)


if __name__ == '__main__':
    unittest.main()
