"""A program that cannot move. The usual place is kept free for it from the start, even beside a library that would reach there. At
another place, where the Mac has put something, it starts itself over until the place is free.
test_starts_over.py <the converted tests/windows64/fixed.cpp> <the same, for a place far away>"""
import os
import subprocess
import sys
import tempfile
import unittest

FAR, PROGRAM = sys.argv.pop(), sys.argv.pop()
# Takes the place in the first starts, as many as the file has letters, before the program can.
TAKES = '''
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
__attribute__((constructor)) static void take(void)
{
    struct stat left;
    const char *file = getenv("TAKES");
    if (stat(file, &left) || !left.st_size) return;
    truncate(file, left.st_size - 1);
    mmap((void *)0x7ff600000000, 0x4000, PROT_READ, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
}
'''


# As large as the code of a large game: from where macOS puts libraries it reaches past 0x140000000.
LARGE = '__asm__(".globl _large\\n.zerofill __DATA,__bss,_large,0x50000000,14");'


class StartsOver(unittest.TestCase):
    def test_a_large_library_leaves_the_usual_place_alone(self):
        with tempfile.TemporaryDirectory() as work:
            source, library = os.path.join(work, 'large.c'), os.path.join(work, 'large.dylib')
            with open(source, 'w') as f: f.write(LARGE)
            os.makedirs(os.path.join(work, 'Library/Application Support'))
            subprocess.run(['clang', '-dynamiclib', '-o', library, source], check=True)
            env = {'HOME': work, 'PATH': '/usr/bin:/bin', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy', 'RR95_DEBUG_OUTPUT': '1',
                   'DYLD_INSERT_LIBRARIES': library}
            for _ in range(8):
                done = subprocess.run([PROGRAM, '--clock', 'virtual'], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=50)
                self.assertEqual(done.returncode, 0, done.stdout)

    def run_with(self, times):
        with tempfile.TemporaryDirectory() as work:
            source, library, left = (os.path.join(work, n) for n in ('takes.c', 'takes.dylib', 'left'))
            with open(source, 'w') as f: f.write(TAKES)
            with open(left, 'w') as f: f.write('x' * times)
            os.makedirs(os.path.join(work, 'Library/Application Support'))
            subprocess.run(['clang', '-dynamiclib', '-o', library, source], check=True)
            env = {'HOME': work, 'PATH': '/usr/bin:/bin', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy', 'RR95_DEBUG_OUTPUT': '1',
                   'DYLD_INSERT_LIBRARIES': library, 'TAKES': left}
            done = subprocess.run([FAR, '--clock', 'virtual'], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=50)
            return done.returncode, done.stdout, os.path.getsize(left)

    def test_it_runs_at_once(self):
        self.assertEqual(self.run_with(0)[0], 0)

    def test_it_starts_over_until_the_place_is_free(self):
        code, said, left = self.run_with(7)
        self.assertEqual((code, left), (0, 0), said)
        self.assertNotIn('something else', said)

    def test_it_gives_up_in_the_end(self):
        code, said, left = self.run_with(1000)
        self.assertNotEqual(code, 0)
        self.assertGreater(left, 900)
        self.assertIn('only runs at 0x7ff600000000, where something else is', said)


if __name__ == '__main__': unittest.main()
