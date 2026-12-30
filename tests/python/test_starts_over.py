"""A program that cannot move, where the Mac has put something in its place: it starts itself over until the place is free.
test_starts_over.py <the converted tests/windows64/fixed.cpp>"""
import os
import subprocess
import sys
import tempfile
import unittest

PROGRAM = sys.argv.pop()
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
    mmap((void *)0x140000000, 0x4000, PROT_READ, MAP_PRIVATE | MAP_ANON | MAP_FIXED, -1, 0);
}
'''


class StartsOver(unittest.TestCase):
    def run_with(self, times):
        with tempfile.TemporaryDirectory() as work:
            source, library, left = (os.path.join(work, n) for n in ('takes.c', 'takes.dylib', 'left'))
            with open(source, 'w') as f: f.write(TAKES)
            with open(left, 'w') as f: f.write('x' * times)
            os.makedirs(os.path.join(work, 'Library/Application Support'))
            subprocess.run(['clang', '-dynamiclib', '-o', library, source], check=True)
            env = {'HOME': work, 'PATH': '/usr/bin:/bin', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy', 'RR95_DEBUG_OUTPUT': '1',
                   'DYLD_INSERT_LIBRARIES': library, 'TAKES': left}
            done = subprocess.run([PROGRAM, '--clock', 'virtual'], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=50)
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
        self.assertIn('only runs at 0x140000000, where something else is', said)


if __name__ == '__main__': unittest.main()
