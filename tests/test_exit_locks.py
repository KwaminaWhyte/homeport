"""A lock at file or function level must outlive the program's exit.

exit() destroys static C++ objects while the kit's own threads still run. A thread that then takes a destroyed std::mutex ends the
program with an abort. `static std::mutex &name = *new std::mutex;` is never destroyed.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LOCK = r'std::(?:recursive_|shared_|timed_)?(?:mutex|condition_variable)(?:_any)?'
STATIC = re.compile(rf'^\s*(?:static|thread_local)\s+(?:inline\s+)?{LOCK}\s+\w')
AT_FILE_LEVEL = re.compile(rf'^(?:inline\s+)?{LOCK}\s+\w')


def destroyed_at_exit(text):
    return [number for number, line in enumerate(text.splitlines(), 1) if STATIC.match(line) or AT_FILE_LEVEL.match(line)]


class ExitLocks(unittest.TestCase):
    def test_what_is_found(self):
        self.assertEqual(destroyed_at_exit('static std::mutex a;\n    static std::mutex b;\nstd::recursive_mutex c;\n'), [1, 2, 3])
        self.assertEqual(destroyed_at_exit('static std::mutex &a = *new std::mutex;\nstruct S {\n    std::mutex b;\n};\n'), [])

    def test_none_in_the_kit(self):
        files = [path for folder in ('kit/src', 'convert') for path in (ROOT / folder).rglob('*') if path.suffix in ('.cpp', '.h', '.mm')]
        self.assertGreater(len(files), 50)
        found = [f'{path.relative_to(ROOT)}:{line}' for path in files for line in destroyed_at_exit(path.read_text())]
        self.assertEqual(found, [])


if __name__ == '__main__':
    unittest.main()
