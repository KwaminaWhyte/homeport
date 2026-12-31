#!/usr/bin/env python3
"""A game's code and its runner carry a number for what they agree on (app/build_code.py's layout). Other registers, tables or calls are
another number, and a runner with code that has another one, or none, says so and ends before the game runs."""
import glob, os, re, shutil, subprocess, sys, tempfile, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
while not os.path.exists(os.path.join(ROOT, 'app/build_code.py')):
    ROOT = os.path.dirname(ROOT)
sys.path.insert(0, os.path.join(ROOT, 'app'))
import build_code


def of_converter(name):
    """A file of convert/, in whichever of its folders it lies."""
    found, = glob.glob(os.path.join(ROOT, 'convert', name)) + glob.glob(os.path.join(ROOT, 'convert/*', name))
    return found


ALERT = '''#include <CoreFoundation/CoreFoundation.h>
SInt32 shown(CFTimeInterval t, CFOptionFlags f, CFURLRef a, CFURLRef b, CFURLRef c, CFStringRef title, CFStringRef text, CFStringRef one, CFStringRef two,
    CFStringRef three, CFOptionFlags *answer) { char all[200]; CFStringGetCString(title, all, 200, kCFStringEncodingUTF8); printf("%s", all); fflush(stdout); return 0; }
'''


class Number(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.folder)
        for name in {n for names in build_code.HEADERS.values() for n in names}:
            shutil.copy(of_converter(name), self.folder)

    def changed(self, name, old, new):
        """Whether the numbers of 32 and of 64 bits change with this in a header."""
        path, before = os.path.join(self.folder, name), [build_code.layout(w, self.folder) for w in (False, True)]
        with open(path) as f:
            text = f.read()
        self.assertIn(old, text)
        with open(path, 'w') as f:
            f.write(text.replace(old, new, 1))
        after = [build_code.layout(w, self.folder) for w in (False, True)]
        with open(path, 'w') as f:
            f.write(text)
        return [a != b for a, b in zip(before, after)]

    def test_the_app_and_the_repository_have_the_same(self):
        self.assertEqual([build_code.layout(w, self.folder) for w in (False, True)], [build_code.layout(w) for w in (False, True)])

    def test_what_changes_it(self):
        self.assertEqual(self.changed('guest.h', 'uint32_t eax, ecx', 'uint32_t ecx, eax'), [True, False])
        self.assertEqual(self.changed('guest.h', 'void guest_resume(Cpu *c, ', 'void guest_resume(Cpu *c, int more, '), [True, False])
        self.assertEqual(self.changed('guest64.h', 'typedef struct Cpu64 {', 'typedef struct Cpu64 { int more;'), [False, True])
        self.assertEqual(self.changed('flow64.h', 'void guest_slice64(Cpu64 *c);', 'void guest_slice64(Cpu64 *c, int more);'), [False, True])
        self.assertEqual(self.changed('runtime64.h', 'guest_module_count64, ', ''), [False, True])
        self.assertEqual(self.changed('guest_files.h', 'uint32_t module;', 'uint64_t module;'), [True, True])

    def test_what_does_not(self):
        self.assertEqual(self.changed('guest.h', '/* ', '/* Another word. '), [False, False])
        self.assertEqual(self.changed('guest.h', '\n\n', '\n\n\n'), [False, False])

    def test_every_header_of_the_generated_code_counts(self):
        named = set()
        for name in 'convert.py', 'convert64.py', 'left_out.py', 'movable.py', 'newer_to_c.py':
            with open(of_converter(name)) as f:
                named |= set(re.findall(r'#include "(\w+\.h)"', f.read()))
        counted = {n for names in build_code.HEADERS.values() for n in names}
        self.assertGreater(len(named), 4)
        self.assertEqual(named - counted, {'program.h', 'newer.h'})  # written with the program, which has all of it itself
        for wide, names in build_code.HEADERS.items():
            for name in names:
                with open(of_converter(name)) as f:
                    self.assertLessEqual(set(re.findall(r'#include "(\w+\.h)"', f.read())), set(names), name)


@unittest.skipUnless(sys.platform == 'darwin' and shutil.which('clang'), 'needs clang on a Mac')
class Start(unittest.TestCase):
    """app/runner/layout.c with a runner and a game of a few lines, linked as app/CMakeLists.txt and make_game.py link them."""
    def test_who_may_start(self):
        with tempfile.TemporaryDirectory() as folder:
            def write(name, text):
                with open(os.path.join(folder, name), 'w') as f: f.write(text)

            def clang(*arguments): subprocess.run(['clang', '-w', *arguments], cwd=folder, check=True)

            def library(layout, call='there'):
                write('game.c', (f'const char guest_layout[] = "{layout}";' if layout else '') + ('const int table = 7;' if layout else '')
                      + f'void {call}(void); void game(void) {{ {call}(); }}')
                clang('-c', 'game.c', '-o', 'game.o')
                build_code.loosen(os.path.join(folder, 'game.o'))
                clang('-dynamiclib', '-undefined', 'dynamic_lookup', '-install_name', '@rpath/libgame.dylib', 'game.o', '-o', 'libgame.dylib')

            library('one')
            write('layout.h', '#define GUEST_LAYOUT "one"\n')
            write('main.c', '#include <stdio.h>\nextern const int table; void game(void); void there(void) { printf("plays %d", table); } int main(void) { game(); }')
            shutil.copy(os.path.join(ROOT, 'app/runner/layout.c'), folder)
            write('alert.c', ALERT)     # instead of a window on the screen of whoever runs the test
            clang('-I.', '-DCFUserNotificationDisplayAlert=shown', 'main.c', 'layout.c', 'alert.c', '-framework', 'CoreFoundation', '-Wl,-e,_layout_main', '-Wl,-export_dynamic', '-Wl,-weak_library,libgame.dylib', '-Wl,-rpath,@executable_path', '-o', 'runner')

            def start(**screen):
                around = {k: v for k, v in os.environ.items() if not k.startswith('SDL_')}
                run = subprocess.run([os.path.join(folder, 'runner')], capture_output=True, text=True, timeout=60, env={**around, **screen})
                return run.returncode, run.stdout, 'Convert this game again' in run.stderr
            self.assertEqual(start(), (0, 'plays 7', False))
            for layout, call in (('two', 'there'), ('', 'there'), ('two', 'gone'), ('', 'gone')):  # '': from before there was a number, and a table
                library(layout, call)
                self.assertEqual(start(SDL_VIDEO_DRIVER='dummy'), (70, '', True), (layout, call))
                self.assertEqual(start(), (70, 'This game needs to be converted again', True), (layout, call))


if __name__ == '__main__':
    unittest.main()
