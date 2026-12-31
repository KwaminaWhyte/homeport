#!/usr/bin/env python3
"""The terms in a package are shown before it is opened, and nobody agrees for the player. Made-up installers, nothing is run."""
import io, json, os, subprocess, sys, tempfile, unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
sys.path.insert(0, os.path.join(ROOT, 'app'))
import peel, terms
import peel_fixtures as fix

EULA = 'End User Licence Agreement\r\n\r\nBy installing this game you agree to the following terms. You may play it on one computer. You may not sell the copyright.\r\n'
GERMAN = 'Lizenzvertrag\r\n\r\nMit der Installation stimmen Sie diesen Bedingungen zu. Diese Lizenz gilt f\u00fcr einen Rechner. Copyright 2001 der Autor.\r\n'
GPL = '                    GNU GENERAL PUBLIC LICENSE\n                       Version 2, June 1991\n\n Everyone is permitted to copy and distribute verbatim copies of this license document.\n'
RTF = r'{\rtf1\ansi\ansicpg1252{\fonttbl{\f0 Arial;}}{\*\generator Word;}\f0\b Licence agreement\b0\par By installing the game you agree not to sell it. \'a9 2004 Some\u8217?s maker \{all\}\par}' + ' '


class Case(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.addCleanup(setattr, terms, 'asker', None)
        self.base = folder.name

    def put(self, name, data):
        path = os.path.join(self.base, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(data)
        return path


class Reading(Case):
    def test_every_installer_kind(self):
        script = b'IFPS' + b'\1' * 60
        words = 'By installing this game you agree'
        for name, reader, data in (
                ('inno', terms.inno, fix.inno(script, terms=EULA.encode())), ('inno plain', terms.inno, fix.inno(script, False, EULA.encode())),
                ('nsis', terms.nsis, fix.nsis(EULA)), ('nsis deflate', terms.nsis, fix.nsis(EULA, 'deflate')), ('nsis parts', terms.nsis, fix.nsis(EULA, solid=False)),
                ('nsis parts deflate', terms.nsis, fix.nsis(EULA, 'deflate', False)), ('nsis wide', terms.nsis, fix.nsis(EULA, wide=True)),
                ('msi', terms.msi, fix.msi({'f': ('TARGETDIR', 'a')}, {'TARGETDIR': ('', 'SourceDir')}, terms=EULA))):
            text = reader(self.put(name + '.exe', data))
            self.assertIsNotNone(text, name)
            self.assertTrue(text.startswith('End User Licence Agreement\n\n') and words in text, (name, text))
        for name, reader, data in (('i', terms.inno, fix.inno(script)), ('n', terms.nsis, fix.nsis('Next')), ('x', terms.nsis, fix.program()), ('m', terms.msi, fix.msi({'f': ('TARGETDIR', 'a')}, {'TARGETDIR': ('', 'SourceDir')}))):
            self.assertIsNone(reader(self.put(name, data)), name)

    def test_cut_off_installers_do_not_stop_the_reader(self):
        whole = fix.nsis(EULA)
        asker = terms.Asker(lambda **what: None, self.base, listen=lambda: '')
        for cut in range(1536, len(whole), 7):
            path = self.put('cut.exe', whole[:cut])
            terms.nsis_header(path)
        path = self.put('broken.msi', b'\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1' + b'\xff' * 2000)
        asker.package(peel.Item(path, 'broken.msi', 2000, 'msi'))

    def test_rich_text_and_web_pages(self):
        text = terms.plain(RTF)
        self.assertEqual(text, 'Licence agreement\nBy installing the game you agree not to sell it. \u00a9 2004 Some\u2019s maker {all}')
        self.assertIn('Licence agreement', terms.nsis(self.put('r', fix.nsis(RTF))))
        self.assertEqual(terms.plain('<html><head><title>x</title></head><body><p>One &amp; two</p>three</body></html>'), 'One & two\nthree')

    def test_the_english_text_of_several(self):
        self.assertTrue(terms.best([GERMAN, EULA]).startswith('End User'))
        self.assertTrue(terms.best([GERMAN]).startswith('Lizenz'))

    def test_what_a_player_has_to_agree_to(self):
        mit = 'Permission is hereby granted, free of charge, to any person obtaining a copy of this software, to deal in the Software without restriction.'
        for text, page, ask in ((EULA, True, True), (EULA, False, True), (GERMAN, False, True), (GPL, True, False), (mit, True, False), (EULA + GPL, True, True), (EULA + mit, False, True),
                                ('This game is freeware. Copyright 2001 the author. Do not sell it to others please.', True, True), ('This game is freeware. Copyright 2001 the author. Do not sell it.', False, False)):
            self.assertEqual(terms.asks(text, page), ask, (text[:40], page))

    def test_files_beside_a_game(self):
        for name in ('EULA.txt', 'docs/license.rtf', 'Game License Agreement.txt', 'terms_of_use.html'):
            self.put('g/' + name, EULA.encode())
        for name in ('readme.txt', 'third-party licenses.txt', 'a/b/eula.txt', 'license-SDL.txt', 'licence.dll', 'licenseplates.dds'):
            self.put('g/' + name, EULA.encode())
        self.assertEqual(sorted(name for name, _ in terms.beside(os.path.join(self.base, 'g'))), ['EULA.txt', 'Game License Agreement.txt', 'license.rtf', 'terms_of_use.html'])


class Asking(Case):
    def test_only_the_player_agrees_and_once(self):
        path, said = self.put('setup.exe', fix.inno(terms=EULA.encode())), []
        item = peel.Item(path, 'setup.exe', 1, 'inno')
        say = lambda **what: said.append(what)
        for answer in ('', 'agreed\n', 'yes\n', 'agreed ' + '0' * 64 + '\n'):
            with self.assertRaises(SystemExit):
                terms.Asker(say, self.base, listen=lambda: answer).package(item)
            self.assertIn('did not agree', said[-1]['error'])
        self.assertFalse(os.path.exists(os.path.join(self.base, 'Homeport')))
        asked = said[0]['terms']
        self.assertEqual((asked['name'], asked['text'][:16]), ('setup.exe', 'End User Licence'))
        terms.Asker(say, self.base, listen=lambda: f'agreed {asked["id"]}\n').package(item)
        del said[:]
        terms.Asker(say, self.base, listen=lambda: self.fail('asked again')).package(item)      # Homeport remembers
        terms.Asker(say, self.base + '/other', [asked['id']], lambda: self.fail('asked')).package(item)
        self.assertEqual(said, [])
        self.put('setup.exe', fix.inno(terms=EULA.replace('one', 'two').encode()))      # other terms are other terms
        with self.assertRaises(SystemExit):
            terms.Asker(say, self.base, listen=lambda: '').package(item)

    def test_nothing_is_unpacked_before_the_answer(self):
        tools = os.path.join(self.base, 'tools')
        os.makedirs(tools)
        fix.stand_ins(tools, {'setup.exe': {'tool': 'innoextract', 'files': {'app/Game.exe': fix.program()}}})
        place = self.put('mine/setup.exe', fix.inno(terms=EULA.encode()))
        temporary, home = os.path.join(self.base, 'temporary'), os.path.join(self.base, 'home')
        os.makedirs(temporary), os.makedirs(home)
        calls = lambda: open(os.path.join(temporary, 'calls')).read() if os.path.exists(os.path.join(temporary, 'calls')) else ''

        def run(answer, *more):
            out = os.path.join(self.base, 'loose')
            r = subprocess.run([sys.executable, '-B', os.path.join(ROOT, 'app/make_game.py'), 'peel', place, out, *more], input=answer, stdout=subprocess.PIPE, text=True,
                               env=dict(os.environ, HOME=home, TMPDIR=temporary, HOMEPORT_PEEL_TOOLS=tools))
            return r.returncode, [json.loads(l) for l in r.stdout.splitlines()], os.path.exists(out)
        code, lines, there = run('')
        self.assertEqual((code, there), (1, False), lines)
        this = next(l['terms']['id'] for l in lines if 'terms' in l)
        self.assertEqual(calls(), '')
        code, lines, there = run('', '--agreed', this)
        self.assertEqual((code, there), (0, True), lines)


if __name__ == '__main__':
    unittest.main()
