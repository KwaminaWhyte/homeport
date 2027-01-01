#!/usr/bin/env python3
"""What has to be true before Homeport is passed on: its libraries are of today's recipe, and it holds no path of whoever built it."""
import hashlib, json, os, pwd, shutil, subprocess, sys, tempfile, unittest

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


# GitHub as release.sh sees it, kept in the file $HUB. git answers as on a clean main, and curl breaks as often as $BREAKS says.
HUB = {
    'git': '''case "$*" in
"remote get-url origin") echo git@github.com:KwaminaWhyte/homeport.git ;;
"rev-parse -q --verify"*) exit 1 ;;
rev-parse*) echo 0123456789abcdef ;;
"tag -l"*) echo v0.0.9 ;;
esac''',
    'gh': '''exec "$PYTHON" - "$@" <<'PY'
import json, os, re, sys
said, words = ' '.join(sys.argv[1:]), sys.argv[1:]
with open(os.environ['HUB']) as f: hub = json.load(f)
if words[0] == 'auth': print('token')
elif words[:2] == ['release', 'create']: hub.update(draft='--draft' in words, made=hub['made'] + 1)
elif 'DELETE' in words: hub['files'] = {n: f for n, f in hub['files'].items() if f'/assets/{f[0]}' not in said}
elif 'PATCH' in words: hub['draft'] = hub['draft'] and 'draft=false' not in words
elif '/assets?' in said:
    name = re.search('name == "(.*?)"', said)[1]
    if name in hub['files']: print(*hub['files'][name])
elif hub['draft']: print(7)
with open(os.environ['HUB'], 'w') as f: json.dump(hub, f)
PY''',
    'curl': '''exec "$PYTHON" - "$@" <<'PY'
import hashlib, json, os, sys
path, name = next(w[1:] for w in sys.argv if w.startswith('@') and '/release/' in w), sys.argv[-1].split('name=')[1]
with open(os.environ['HUB']) as f: hub = json.load(f)
hub['sent'] += 1
broken = hub['sent'] <= int(os.environ['BREAKS'])
with open(path, 'rb') as f: hub['files'][name] = [hub['sent'], 'starter' if broken else 'uploaded', 'null' if broken else 'sha256:' + hashlib.sha256(f.read()).hexdigest()]
with open(os.environ['HUB'], 'w') as f: json.dump(hub, f)
sys.exit(22 if broken else 0)
PY''',
    'sleep': 'exit 0'}


class Publish(unittest.TestCase):
    """A release is public when every file has arrived whole, and not before."""
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = root = folder.name
        os.makedirs(f'{root}/tools'), os.makedirs(f'{root}/app'), os.makedirs(f'{root}/docs/releases'), os.makedirs(f'{root}/build/release/0.1.0/sources')
        shutil.copy(f'{ROOT}/app/release.sh', f'{root}/app/release.sh')
        for name, text in HUB.items():
            with open(f'{root}/tools/{name}', 'w') as f: f.write(f'#!/bin/sh\n{text}\n')
            os.chmod(f'{root}/tools/{name}', 0o755)
        whole = hashlib.sha256(b'app').hexdigest()
        for name, text in (('app/version.txt', '0.1.0\n'), ('docs/releases/0.1.0.md', 'new'), ('CHANGELOG.md', '# Changelog\n\n## 0.1.0, today\n'), ('build/release/0.1.0/Homeport-0.1.0.zip', 'app'),
                           ('build/release/0.1.0/sources/a.tar.gz', 'source a'), ('build/release/0.1.0/sources/b.tar.gz', 'source b'),
                           ('build/release/0.1.0/notes.md', f'0123456789abcdef {whole}'), ('hub', json.dumps({'draft': False, 'made': 0, 'sent': 0, 'files': {}}))):
            with open(f'{root}/{name}', 'w') as f: f.write(text)

    def publish(self, breaks):
        run = subprocess.run(['/bin/bash', f'{self.root}/app/release.sh', 'publish'], capture_output=True, text=True,
                             env={'PATH': f'{self.root}/tools:/usr/bin:/bin', 'HOME': self.root, 'HUB': f'{self.root}/hub', 'PYTHON': sys.executable, 'BREAKS': str(breaks)})
        with open(f'{self.root}/hub') as f: return run.returncode, json.load(f), run.stderr

    def test_a_broken_connection_is_tried_again(self):
        code, hub, said = self.publish(breaks=2)
        self.assertEqual((code, hub['draft'], hub['made'], hub['sent'], [f[1] for f in hub['files'].values()]), (0, False, 1, 5, ['uploaded'] * 3), said)

    def test_what_never_arrives_stays_a_draft_and_the_next_try_goes_on(self):
        code, hub, said = self.publish(breaks=99)
        self.assertEqual((code, hub['draft']), (1, True), said)
        self.assertIn('Nothing is public yet', said)
        sent = hub['sent']
        code, hub, said = self.publish(breaks=0)
        self.assertEqual((code, hub['draft'], hub['made'], hub['sent'] - sent, len(hub['files'])), (0, False, 1, 3, 3), said)


if __name__ == '__main__':
    unittest.main()
