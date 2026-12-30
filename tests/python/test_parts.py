"""What the converter imports has to be in Homeport too: app/parts.sh names each file."""
import os, re, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.realpath(__file__)))
while not os.path.exists(os.path.join(ROOT, 'app/parts.sh')):
    ROOT = os.path.dirname(ROOT)
IMPORT = re.compile(r'^\s*(?:import ([\w, ]+)|from (\w+) import)', re.M)


class Parts(unittest.TestCase):
    def test_every_file_of_the_converter_is_packed(self):
        with open(os.path.join(ROOT, 'app/parts.sh')) as f:
            text = f.read()
        packed = {name for group in re.findall(r'convert/[\w/]*\{([^}]*)\}\.py', text) for name in group.split(',')}
        there = {name[:-3]: os.path.join(folder, name) for folder, _, names in os.walk(os.path.join(ROOT, 'convert'))
                 for name in names if name.endswith('.py')}
        needed, todo = set(), ['convert', 'convert64', 'survey']
        while todo:
            if (name := todo.pop()) in needed:
                continue
            needed.add(name)
            with open(there[name]) as f:
                for several, one in IMPORT.findall(f.read()):
                    todo += [m for m in re.findall(r'\w+', several or one) if m in there]
        self.assertGreater(len(needed), 15)
        self.assertEqual(sorted(needed - packed), [])
        self.assertEqual(sorted(packed - set(there)), [])


if __name__ == '__main__':
    unittest.main()
