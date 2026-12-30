#!/usr/bin/env python3
"""app/licences.py: no part goes into the app without a licence text, and no text is empty."""
import os
import sys
import tempfile
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
sys.path.insert(0, os.path.join(ROOT, 'app'))
import licences
from licences import Text, gather, sources

LICENCE = 'Copyright (c) Nobody. Permission is granted.\n'
MACH_O = b'\xcf\xfa\xed\xfe' + bytes(28)


class Licences(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name
        self.parts = os.path.join(self.folder, 'parts')
        self.write('parts/tools/one', MACH_O)
        self.write('parts/packages/two/__init__.py', b'')

    def write(self, name, what):
        path = os.path.join(self.folder, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(what if isinstance(what, bytes) else what.encode())
        return path

    def wrong(self, *texts, known=('tools/one', 'packages/two')):
        return gather([('all.txt', list(known), list(texts))], self.parts)[1]

    def test_everything_there(self):
        texts = [Text('One', self.write('one.txt', LICENCE)), Text('Two', say='Two is in the public domain.')]
        files, wrong = gather([('all.txt', ['tools/*', 'packages/two'], texts)], self.parts)
        self.assertEqual(wrong, [])
        self.assertEqual(files['all.txt'], f'==== One ====\n\n{LICENCE}\n==== Two ====\n\nTwo is in the public domain.\n')

    def test_a_text_that_is_missing_or_empty(self):
        gone = os.path.join(self.folder, 'gone.txt')
        self.assertEqual(self.wrong(Text('One', gone), Text('Two', self.write('two.txt', ' \n'))),
                         [f'One: there is no {gone}', f'Two: {self.folder}/two.txt has no text'])

    def test_a_file_that_is_no_licence(self):
        self.assertIn('is not a licence', self.wrong(Text('One', self.write('one.txt', '404: Not Found')))[0])
        self.assertIn('is not a licence', self.wrong(Text('One', self.write('one.txt', '<HTML>Copyright</HTML>')))[0])

    def test_a_heading_with_nothing_below(self):
        path = self.write('several.txt', f'==== a ====\n\n{LICENCE}\n==== b ====\n\n==== c ====\n\n{LICENCE}')
        self.assertEqual(self.wrong(Text('Several', path)), [f'Several: {path} has nothing below "b"'])

    def test_a_comment_in_a_header(self):
        path = self.write('header.h', '/* What it does. */\n/* Copyright Somebody.\n * Permission is granted. */\nint x;\n')
        self.assertEqual(Text('Header', path, word='Somebody').read(), '/* Copyright Somebody.\n * Permission is granted. */')
        self.assertIn('has no text', self.wrong(Text('Header', path, word='Nobody'))[0])

    def test_a_part_that_no_text_is_for(self):
        text = Text('One', self.write('one.txt', LICENCE))
        self.write('parts/tools/lib/libnew.dylib', MACH_O)
        self.write('parts/tools/script', '#!/bin/sh\n')
        self.assertEqual(self.wrong(text), ['tools/lib/libnew.dylib is in the app, and app/licences.py has no text for it'])
        self.assertEqual(self.wrong(text, known=['tools/one', 'tools/lib/*']), ['packages/two is in the app, and app/licences.py has no text for it'])

    def test_a_windows_library(self):
        text = Text('One', self.write('one.txt', LICENCE))
        self.write('parts/convert/own/32/msvcp140.dll', b'MZ\x90\0')
        self.assertEqual(self.wrong(text), ['convert/own/32/msvcp140.dll is in the app, and app/licences.py has no text for it'])
        self.assertEqual(self.wrong(text, known=['tools/one', 'packages/two', 'convert/own/*/msvcp140.dll']), [])

    def test_a_text_for_what_is_not_there(self):
        text = Text('One', self.write('one.txt', LICENCE))
        self.assertEqual(self.wrong(text, known=['tools/*', 'packages/*', 'libraries/old.dylib']),
                         ['app/licences.py has a text for libraries/old.dylib, which is not in the app'])

    def test_sources_of_a_formula(self):
        one, two = 'a' * 64, 'b' * 64
        recipe = f'''  url "https://example.org/a.tar.gz"
  mirror "https://example.net/a.tar.gz"
  sha256 "{one}"
  livecheck do
    url "https://example.org/"
  end
  patch do
    url "https://example.org/b.patch"
    sha256 "{two}"
  end
'''
        self.assertEqual(sources(recipe), [('https://example.org/a.tar.gz', one), ('https://example.org/b.patch', two)])

    def test_libraries_built_here(self):
        os.chdir(ROOT)
        for name in ('sdl', 'fluid', 'xz'):
            folder, address, checksum = licences.library(name)
            self.assertIn(folder.split('-')[1], address)
            self.assertEqual(len(checksum), 64)

    def test_innoextract_built_here(self):
        os.chdir(ROOT)
        folder, commit, version = licences.innoextract(self.folder)
        self.assertFalse(os.path.exists(folder))  # then its text is missing, which stops the build
        self.assertEqual((len(commit), version.count('.')), (40, 2))
        built = os.path.dirname(self.write(f'innoextract-{commit[:12]}-123/LICENSE', LICENCE))
        self.assertEqual(licences.innoextract(self.folder)[0], built)


if __name__ == '__main__':
    unittest.main()
