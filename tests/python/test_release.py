#!/usr/bin/env python3
"""What has to be true before Homeport is passed on: its libraries are of today's recipe, and it holds no path of whoever built it."""
import os, pwd, shutil, subprocess, sys, tempfile, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'app'))
import own_paths

# Stand-ins for the tools that libraries.sh starts. They fetch and build nothing: cmake writes down what it was asked.
TOOLS = {
    'tar': 'exit 0',
    'cmake': '''[ -z "$FAIL" ] || exit 1
if [ "$1" = --build ]; then
    prefix=$(dirname "$2")/prefix; mkdir -p "$prefix/lib"; echo new > "$prefix/lib/$(basename "$2")"; echo "built $(basename "$2")" >> "$LOG"
    [ "$(basename "$2")" != fluid ] || [ -f "$2/gcem.zip" ] || { echo "curl gcem.zip" >> "$LOG"; echo zip > "$2/gcem.zip"; }
fi'''}


class Libraries(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.root = self.folder.name
        os.makedirs(self.path('tools'))
        for name, text in TOOLS.items():
            with open(self.path('tools', name), 'w') as f: f.write(f'#!/bin/sh\n{text}\n')
            os.chmod(self.path('tools', name), 0o755)
        with open(self.path('fetch_source.sh'), 'w') as f: f.write('#!/bin/sh\n[ -f "$1" ] || { echo made > "$1"; echo "curl $(basename "$1")" >> "$LOG"; }\n')
        os.chmod(self.path('fetch_source.sh'), 0o755)
        with open(os.path.join(ROOT, 'app/libraries.sh')) as f: self.script(f.read())

    def path(self, *names): return os.path.join(self.root, *names)

    def script(self, text):
        self.text = text
        with open(self.path('libraries.sh'), 'w') as f: f.write(text)

    def run_it(self, fail=''):
        """What was fetched and built, and how the script ended."""
        open(self.path('log'), 'w').close()
        run = subprocess.run(['/bin/bash', self.path('libraries.sh'), self.path('out')], capture_output=True, text=True,
                             env={'PATH': self.path('tools') + ':/usr/bin:/bin', 'LOG': self.path('log'), 'FAIL': fail, 'HOME': self.root})
        with open(self.path('log')) as f: return f.read().split('\n')[:-1], run.returncode, run.stderr

    BUILT = ['built xz', 'built sdl', 'built fluid']

    def test_once_and_again_when_the_script_changed(self):
        done, code, said = self.run_it()
        self.assertEqual((code, [d for d in done if d.startswith('built')]), (0, self.BUILT), said)
        self.assertEqual(self.run_it()[:2], ([], 0))
        with open(self.path('out/prefix/lib/old'), 'w') as f: f.write('of the build before')
        self.script(self.text + '# changed\n')
        self.assertEqual(self.run_it()[:2], (self.BUILT, 0))      # and nothing is fetched a second time
        self.assertFalse(os.path.exists(self.path('out/prefix/lib/old')))
        self.assertEqual(self.run_it()[:2], ([], 0))

    def test_a_build_from_before_there_were_checksums(self):
        os.makedirs(self.path('out/prefix'))
        open(self.path('out/prefix/.built'), 'w').close()
        done, code, said = self.run_it()
        self.assertEqual((code, [d for d in done if d.startswith('built')]), (0, self.BUILT), said)

    def test_a_build_that_failed_is_not_taken(self):
        self.assertNotEqual(self.run_it(fail='yes')[1], 0)
        self.assertEqual([d for d in self.run_it()[0] if d.startswith('built')], self.BUILT)


class OwnPaths(unittest.TestCase):
    def test_what_is_a_path_of_the_builder(self):
        find = own_paths.pattern('me', '/Volumes/Homes/me', ['/private/tmp/kit'])
        for text in (b'x/Users/me/a.c\0', b'/Users/me', b'/users/Me/a', b'/Volumes/Homes/me/a', b'/private/tmp/kit/build', '/Users/me/a'.encode('utf-16-le')):
            self.assertTrue(find.search(text), text)
        for text in (b'https://github.com/me/homeport', b'/Users/menu/a', b'/Users/me-2/a', b'/Users/some name/a', b'/private/tmp/kitchen', '/Users/menu'.encode('utf-16-le')):
            self.assertIsNone(find.search(text), text)

    def test_names_and_links(self):
        with tempfile.TemporaryDirectory() as app:
            os.makedirs(f'{app}/Users/me')
            os.symlink('/Users/me/lib.dylib', f'{app}/link')
            self.assertEqual(sorted(file for file, _ in own_paths.told(app, own_paths.pattern('me', '/Users/me'))), ['Users/me', 'link'])

    def build(self, inside):
        """build.sh with stand-ins for all that it starts, and a library that holds this text. HOME is another one, as in a test."""
        with tempfile.TemporaryDirectory() as root:
            os.makedirs(f'{root}/app/window'), os.makedirs(f'{root}/tools')
            for name in ('build.sh', 'stamp_version.sh', 'version.txt', 'own_paths.py', 'window/Info.plist', 'window/icon.png'): shutil.copy(f'{ROOT}/app/{name}', f'{root}/app/{name}')
            shutil.copy(f'{ROOT}/app/window/Look.swift', f'{root}/app/window')
            for name, text in (('app/libraries.sh', ''), ('app/intents.sh', 'echo program > "$2"'), ('app/unpackers.sh', ''), ('app/parts.sh', 'mkdir -p "$1/app-parts/libraries"; printf %s "$INSIDE" > "$1/app-parts/libraries/one.dylib"'),
                               ('tools/swiftc', 'while [ "$1" != -o ]; do shift; done; echo program > "$2"'), ('tools/swift', 'echo icon > "$3"'), ('tools/codesign', 'echo signed >> "$LOG"')):
                with open(f'{root}/{name}', 'w') as f: f.write(f'#!/bin/sh\n{text}\n')
                os.chmod(f'{root}/{name}', 0o755)
            run = subprocess.run(['/bin/bash', f'{root}/app/build.sh', 'build', 'python'], capture_output=True, text=True,
                                 env={'PATH': f'{root}/tools:/usr/bin:/bin', 'HOME': root, 'INSIDE': inside, 'LOG': f'{root}/log'})
            return run.returncode, run.stderr, os.path.exists(f'{root}/log')

    @unittest.skipUnless(sys.platform == 'darwin', 'build.sh is for the Mac')
    def test_the_build_ends_with_the_name_of_the_file(self):
        code, said, signed = self.build('https://github.com/KwaminaWhyte/homeport')
        self.assertEqual((code, signed), (0, True), said)
        code, said, signed = self.build(f'{pwd.getpwuid(os.getuid()).pw_dir}/kit/default.sf2')
        self.assertEqual((code, signed), (1, False), said)
        self.assertIn('Contents/Resources/parts/libraries/one.dylib holds a path of this Mac', said)


if __name__ == '__main__':
    unittest.main()
