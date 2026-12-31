#!/usr/bin/env python3
"""Microsoft's C libraries by name: msvcr70 to msvcr120 are answered by the kit like msvcrt, and what it lacks of them is told."""
import collections, glob, os, re, sys, tempfile, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert', 'translate'), os.path.join(ROOT, 'app'), os.path.join(ROOT, 'tests', 'python')]
import bridge_lists, convert, convert64, survey
from test_converter import convert_main, minimal_pe, write_fixture

VERSIONS = [f'msvcr{number}{debug}' for number in (70, 71, 80, 90, 100, 110, 120) for debug in ('', 'd')]


def written(folder, name, imports, **options):
    return write_fixture(folder, name, dll=False, imagebase=0x400000, imports=imports, **options)


class ByName(unittest.TestCase):
    def test_both_sizes_know_the_libraries(self):
        for name in VERSIONS + ['vcruntime140']:
            self.assertIn(name, convert.BRIDGED_LIBRARIES)
            self.assertTrue(convert64.is_bridged(name))

    def test_a_copy_beside_the_game_is_not_converted(self):
        with tempfile.TemporaryDirectory() as folder:
            write_fixture(folder, 'msvcr100.dll', exports=[('_encode_pointer', 1, 0x1000)])
            exe = written(folder, 'game.exe', [('MSVCR100.dll', ['_encode_pointer', 'sprintf'])])
            out = os.path.join(folder, 'code')
            convert_main(exe, out)
            with open(os.path.join(out, 'program.c')) as f: made = f.read()
            self.assertIn('"_encode_pointer"', made)
            self.assertEqual([name for name in os.listdir(out) if 'msvcr' in name.lower()], [])

    def test_what_is_lacking_is_told(self):
        with tempfile.TemporaryDirectory() as folder:
            exe = written(folder, 'game.exe', [('MSVCR120.dll', ['sprintf', '_not_a_name_of_it'])])
            told = str(survey.survey(exe, survey.bridge_calls(), survey.kit_calls()))
            self.assertIn('_not_a_name_of_it', told)
            out = os.path.join(folder, 'code')
            self.assertIn('; 1 calls the bridge lacks: _not_a_name_of_it\n', convert_main(exe, out))
            with open(f'{out}.log') as f: self.assertEqual(f.read(), 'not in the bridge: _not_a_name_of_it\n')


class Lists(unittest.TestCase):
    def test_no_name_stands_twice(self):
        """The first of two would be taken, whatever the other one does."""
        for wide in (False, True):
            places = collections.defaultdict(list)
            for path in sorted(glob.glob(os.path.join(ROOT, 'convert/*/*.*'))):
                name = os.path.basename(path)
                if not re.match(r'bridge64_(crt|text|stdio)|cpp_exceptions64' if wide else r'bridge_crt', name): continue
                with open(path, encoding='utf-8') as f: text = f.read()
                for one in re.findall(r'\b(?:CRT_AS|SAME64|FORM64|FORMRAW64)\("([^"]+)",', text): places[one].append(name)
                for one in re.findall(r'\b(?:CRT|OWN64|RAW64|CALL64)\((\w+)\)[,}\s]', text): places[one].append(name)
                for one in re.findall(r'\{"([^"]+)", \w', text): places[one].append(name)
            self.assertEqual({one: files for one, files in places.items() if len(files) > 1}, {})

    def test_the_names_that_do_what_another_does(self):
        with open(os.path.join(ROOT, 'convert', 'shared', 'crt_same.inc'), encoding='utf-8') as f:
            pairs = re.findall(r'\bSAME_NAME(64)?\("(\w+)", "(\w+)"\)', f.read())
        self.assertEqual(len(pairs), len({(size, name) for size, name, _ in pairs}))
        calls = bridge_lists.bridge_calls()
        self.assertEqual([other for size, _, other in pairs if not size and other not in calls], [])
        self.assertIn('_atoi_l', calls)
        self.assertNotIn('_not_a_name_of_it', calls)
        self.assertIn('localtime', convert64.bridge_names())


if __name__ == '__main__':
    unittest.main()
