#!/usr/bin/env python3
"""One version, in app/version.txt: what the app is stamped with, and which sources go beside it."""
import os, plistlib, shutil, subprocess, sys, tempfile, unittest, unittest.mock

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'app'))
import source_archives


class Version(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name
        shutil.copy(os.path.join(ROOT, 'app/stamp_version.sh'), self.folder)

    def stamp(self, version, **more):
        """What the app would say of itself, or None when the version is refused."""
        with open(f'{self.folder}/version.txt', 'w') as f: f.write(version + '\n')
        shutil.copy(os.path.join(ROOT, 'app/window/Info.plist'), f'{self.folder}/Info.plist')
        env = {k: v for k, v in os.environ.items() if k != 'HOMEPORT_RELEASE'} | {'GIT_CEILING_DIRECTORIES': os.path.dirname(self.folder)} | more
        if subprocess.run([f'{self.folder}/stamp_version.sh', f'{self.folder}/Info.plist'], env=env, stderr=subprocess.DEVNULL).returncode: return None
        with open(f'{self.folder}/Info.plist', 'rb') as f: return plistlib.load(f)

    def test_ours(self):
        with open(os.path.join(ROOT, 'app/version.txt')) as f: ours = f.read().strip()
        self.assertEqual(self.stamp(ours)['CFBundleShortVersionString'], ours)

    def test_the_number_for_macos_only_grows(self):
        numbers = [int(self.stamp(v)['CFBundleVersion']) for v in ('0.1.2', '0.1.10', '0.2.0', '1.0.0', '1.0.1')]
        self.assertEqual(numbers, sorted(set(numbers)))
        self.assertGreater(numbers[0], 2)       # 0.1.1 had 2

    def test_what_is_no_version(self):
        for wrong in ('', '0.1', 'v0.1.2', '0.1.2-preview', '0.01.2', '0.1.100', '0.1.2 3'): self.assertIsNone(self.stamp(wrong), wrong)

    def test_a_release_and_another_build(self):
        self.assertTrue(self.stamp('0.1.2')['HomeportDevelopment'])
        self.assertNotIn('HomeportDevelopment', self.stamp('0.1.2', HOMEPORT_RELEASE='1'))

    def test_the_commit(self):
        def git(*words): subprocess.run(['git', '-C', self.folder, '-c', 'user.name=a', '-c', 'user.email=a@example.org', *words], check=True, stdout=subprocess.DEVNULL)
        self.assertNotIn('HomeportCommit', self.stamp('0.1.2'))
        git('init', '-q'); git('add', '-A'); git('commit', '-qm', 'one')
        self.assertRegex(self.stamp('0.1.2')['HomeportCommit'], r'^[0-9a-f]{7}(, changed)?$')
        self.assertRegex(self.stamp('0.1.3')['HomeportCommit'], r'^[0-9a-f]{7}, changed$')


class Sources(unittest.TestCase):
    TEXT = f'''One, GPL version 3
    https://github.com/someone/one/archive/{'c' * 40}.tar.gz
    sha256 {'a' * 64}
A module of Go:
    https://proxy.golang.org/golang.org/x/sys/@v/v0.50.0.zip
    h1:dkKZ+x/s=
The others ask for no source. It is here all the same:
Two
    https://example.org/two.tar.gz
    sha256 {'b' * 64}
'''

    def test_only_what_must_go_along(self):
        self.assertEqual(source_archives.wanted(self.TEXT), [(f'https://github.com/someone/one/archive/{"c" * 40}.tar.gz', 'a' * 64),
                                                             ('https://proxy.golang.org/golang.org/x/sys/@v/v0.50.0.zip', 'h1:dkKZ+x/s=')])
        with self.assertRaises(ValueError): source_archives.wanted('One\n')

    def test_names(self):
        for address, name in (('https://github.com/a/universal-detector/archive/refs/tags/1.1.tar.gz', 'universal-detector-1.1.tar.gz'),
                              ('https://proxy.golang.org/golang.org/x/sys/@v/v0.50.0.zip', 'golang.org-x-sys-v0.50.0.zip'),
                              ('https://example.org/two.tar.gz', 'two.tar.gz')): self.assertEqual(source_archives.name(address), name)

    def test_mono_is_fetched_again_only_when_its_recipe_changes(self):
        with tempfile.TemporaryDirectory() as root:
            os.makedirs(f'{root}/{source_archives.MONO}/patches'), os.makedirs(f'{root}/out')
            fetch = f'{root}/{source_archives.MONO}/fetch.sh'
            with open(fetch, 'w') as f: f.write(f'#!/bin/sh\ncd "$(dirname "$0")"; mkdir -p upstream/2021.3; echo source > upstream/2021.3/a; echo once >> {root}/log\n')
            os.chmod(fetch, 0o755)
            with unittest.mock.patch.object(source_archives, 'ROOT', root):
                for _ in range(2): source_archives.mono(f'{root}/out', f'{root}/kept')
                self.assertEqual(os.listdir(f'{root}/out'), ['mono-unity-2021.3-source.tar.xz'])
                with open(f'{root}/{source_archives.MONO}/patches/one.patch', 'w') as f: f.write('new')
                source_archives.mono(f'{root}/out', f'{root}/kept')
            with open(f'{root}/log') as f: self.assertEqual(f.read().count('once'), 2)

    def test_the_list_of_the_app_names_every_gpl_program(self):
        with open(os.path.join(ROOT, 'app/licences.py'), encoding='utf-8') as f: text = f.read()
        above = text.split("'The other tools and libraries for packages")[0]
        for program in ('go-unarc', 'unar and lsar', '7-Zip', 'FluidSynth', 'balrogg', 'Unity Mono'): self.assertIn(program, above[above.index("'Homeport carries these"):])


if __name__ == '__main__': unittest.main()
