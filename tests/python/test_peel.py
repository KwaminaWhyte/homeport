#!/usr/bin/env python3
"""Homeport's chain through repacks, installers and disc images: the readers, the order of the layers, passwords, and
that nothing leaves its folder, fills the disk, lasts for ever or stays behind. The packages are made here. The free
tools are stand-ins that speak like the real ones (peel_fixtures.py); RealTools uses the real ones that are installed."""
import hashlib, io, json, os, random, shutil, signal, socket, struct, subprocess, sys, tempfile, time, unicodedata, unittest, zipfile
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'app'), os.path.join(ROOT, 'tests', 'python')]
import confined, make_game, peel, peel_fixtures as fix, peel_formats as formats
from test_peel_patch import difference

SECRET = 'q7-Tulip'


def tree(folder):
    out = {}
    for at, _, names in os.walk(folder):
        for name in names:
            path = os.path.join(at, name)
            with open(path, 'rb') as f:
                out[os.path.relpath(path, folder).replace(os.sep, '/')] = f.read()
    return out


class Case(unittest.TestCase):
    maxDiff = None

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.base = os.path.realpath(self.temp.name)
        self.work = os.path.join(self.base, 'work')
        self.said = []
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HOMEPORT_')}
        self.env = mock.patch.dict(os.environ, dict(clean, HOME=self.base, HOMEPORT_PEEL_TOOLS=os.path.join(self.base, 'tools')), clear=True)
        self.env.start()

    def tearDown(self):
        self.env.stop()
        self.temp.cleanup()

    def put(self, name, data):
        path = os.path.join(self.base, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(data)
        return path

    def folder(self, name, files):
        for rel, data in files.items():
            self.put(f'{name}/{rel}', data)
        return os.path.join(self.base, name)

    def zip(self, name, files):
        path = os.path.join(self.base, name)
        with zipfile.ZipFile(path, 'w', zipfile.ZIP_DEFLATED) as z:
            for rel, data in files.items():
                z.writestr(rel, data)
        return path

    def tools(self, packages, **more):
        return fix.stand_ins(os.path.join(self.base, 'tools'), packages, **more)

    def peel(self, place, **limits):
        shutil.rmtree(self.work, ignore_errors=True)    # each run has a folder of its own
        os.makedirs(self.work)
        self.peeler = peel.Peeler(self.work, lambda **what: self.said.append(what), limits=peel.Limits(**limits))
        return self.peeler.peel(place)

    def stops(self, why, place, **limits):
        with self.assertRaises(peel.Stop) as caught:
            self.peel(place, **limits)
        self.assertEqual(caught.exception.why, why, (str(caught.exception), caught.exception.detail))
        return f'{caught.exception} {caught.exception.detail}'

    def calls(self, tool):
        with open(os.path.join(self.peeler.temporary, 'calls')) as f:
            return [c[1:] for c in map(json.loads, f) if c[0] == tool]


class Readers(Case):
    def test_freearc_crc_polynomial_is_named(self):
        body = b'ArC\x01\x08lzma:mfbt4:d1m\x00\x6c\x82'
        for name, poly in formats.FREARC_CRC_POLYS.items():
            stored = formats._crc32_reflected(body, poly).to_bytes(4, 'little')
            data = b'ArC\x01' + b'\0' * 1000 + body + stored
            self.assertEqual(formats.freearc_poly(data[-4096:]), name)
            self.assertEqual(formats.freearc_crc_poly(self.put(name + '.bin', data)), name)
        self.assertIsNone(formats.freearc_poly(b'ArC\x01' + b'\0' * 20))

    def test_fitgirl_freearc_is_opened_by_farc(self):
        body = b'ArC\x01\x08lzma:mfbt4:d1m\x00\x6c\x82'
        stored = formats._crc32_reflected(body, formats.FREARC_CRC_POLYS['fitgirl']).to_bytes(4, 'little')
        place = self.put('fg-01.bin', b'ArC\x01' + b'\0' * 4000 + body + stored)
        self.tools({'fg-01.bin': {'tool': 'farc', 'files': {'Game.exe': GAME, 'data/a.txt': b'a'}}})
        self.assertEqual(tree(self.peel(place)), {'Game.exe': GAME, 'data/a.txt': b'a'})
        calls = self.calls('farc')
        self.assertIn('--json', calls[0])
        self.assertIn('--plugin-dir', calls[0])
        self.assertIn('list', calls[0])
        self.assertIn('extract', calls[1])
        self.assertIn('--ram-limit-mb', calls[1])
        self.assertNotIn('damaged', ' '.join(' '.join(c) for c in calls))

    def test_a_soundtrack_that_nothing_here_opens_does_not_cost_the_game(self):
        body = b'ArC\x01\x08lzma:mfbt4:d1m\x00\x6c\x82'
        volume = b'ArC\x01' + b'\0' * 4000 + body + formats._crc32_reflected(body, formats.FREARC_CRC_POLYS['fitgirl']).to_bytes(4, 'little')
        place, song = self.folder('repack', {'fg-01.bin': volume, 'fg-optional-bonus-soundtrack.bin': volume}), 'fg-optional-bonus-soundtrack.bin'
        game, closed = {'tool': 'farc', 'files': {'Game.exe': GAME}}, {'tool': 'farc', 'codec': 'fmp3', 'files': {'a.mp3': b'a'}}
        self.tools({'fg-01.bin': game, song: closed})
        self.assertEqual(tree(self.peel(place)), {'Game.exe': GAME})
        told = [w['warning'] for w in self.said if 'warning' in w]
        self.assertEqual(len(told), 1)
        self.assertIn(song, told[0]), self.assertIn('fmp3', told[0]), self.assertNotIn('damaged', told[0])
        self.assertIn('fmp3', self.stops('shape', os.path.join(place, song)))    # by itself it is the package
        self.tools({'fg-01.bin': dict(game, codec='new'), song: dict(closed, codec='')})
        self.assertIn('fg-01.bin', self.stops('shape', place))

    def test_lha_with_japanese_names(self):
        start, game = '\u30b2\u30fc\u30e0/\u958b\u59cb.exe', '\u30b2\u30fc\u30e0/data/\u7d75.xyz'
        self.tools({'game.lzh': {'tool': 'unar', 'files': {start: fix.program(), game: b'x'}}})
        place = self.put('game.lzh', fix.lha())
        self.assertTrue(peel.packed(place))
        self.assertEqual({unicodedata.normalize('NFC', name) for name in tree(self.peel(place))}, {start, game})

    def test_installers_that_nothing_here_opens(self):
        place = self.zip('g.zip', {'Game 6.0.exe': fix.parts(carried=b'wwgT)H5')})
        self.assertTrue(peel.packed(place))
        self.assertIn('Clickteam', self.stops('shape', place))

    def test_inno_setup_of_a_new_kind(self):
        place = self.put('dl/setup.exe', fix.parts(resources=b'Inno Setup rDlPtS\xcd\xe6\xd7{\x0b*\x02\0\0\0'))
        self.tools({'setup.exe': {'tool': 'innoextract', 'files': {'app/Game.exe': GAME}}})
        self.assertTrue(peel.packed(place))
        self.assertEqual(tree(self.peel(place)), {'Game.exe': GAME})
        self.tools({'setup.exe': {'tool': 'innoextract', 'strange': 'changed', 'files': {}}})    # as version 1.9 answers
        said = self.stops('shape', place)
        self.assertIn('a version after 1.9', said)
        self.assertNotIn('damaged', said)
        self.put('dl/Password.txt', b'pw')
        self.tools({'setup.exe': {'tool': 'innoextract', 'files': {'app/Game.exe': GAME}, 'warns': 'Warning: Encrypted setup not supported; cannot decrypt files', 'lacks': ['app/Game.exe']}})
        self.assertIn('since version 6.5', self.stops('shape', place))

    def test_passwords_in_text_files(self):
        def one(note, words, archive='Data-a.bin'):
            return formats.password_in(note, words.encode() if isinstance(words, str) else words, archive)
        self.assertEqual(one('Password.txt', '123\r\n'), (None, ['123']))
        self.assertEqual(one('Password.txt', 'Password: www.site.com\nhttp://www.site.com\n'), (None, ['www.site.com']))
        self.assertEqual(one('readme.txt', 'Unpack it.\nThe password is: "two words"\n'), (None, ['two words']))
        self.assertEqual(one('readme.txt', 'A password is required.\nHave fun.'), (None, []))
        self.assertEqual(one('readme.txt', '123'), (None, []))      # only a file called Password.txt may be just that
        self.assertEqual(one('Password.txt', 'one\ntwo'), (None, []))
        self.assertEqual(one('Password.txt', 'Password: a1\nPassword: b2'), (None, ['a1', 'b2']))
        self.assertEqual(one('Password.txt', 'x.rar: 1\ndata-*.bin: right one\nPassword: 1'), ('right one', []))
        self.assertEqual(one('Password.txt', 'Password: k\u00f6'.encode('utf-16')), (None, ['k\u00f6']))

    def test_advanced_installer(self):
        small, large = b'abc', bytes(range(256)) * 9
        path = self.put('setup.exe', fix.advinst({'a.dll': (small, False), 'b.7z': (large, True), 'c.7z': (small, True)}))
        entries = formats.advinst_entries(path)
        self.assertEqual([(e['name'], e['size'], e['flipped']) for e in entries], [('a.dll', 3, False), ('b.7z', len(large), True), ('c.7z', 3, True)])
        for entry, data in zip(entries, (small, large, small)):
            to = os.path.join(self.base, 'out-' + entry['name'])
            formats.advinst_extract(path, entry, to)
            with open(to, 'rb') as f:
                self.assertEqual(f.read(), data)
        self.assertEqual(formats.advinst_entries(self.put('up.exe', fix.advinst({'..\\..\\up.7z': (small, False)})))[0]['name'], 'up.7z')
        with self.assertRaises(formats.FormatError):
            formats.advinst_entries(self.put('twice.exe', fix.advinst({'x\\a.7z': (small, False), 'y\\A.7z': (small, False)})))

    def test_inno_script_and_its_texts(self):
        texts = ['{src}\\data-1.arc', '{app}', 'x', SECRET, 'a longer text, with 12 words or so']
        for compressed in (True, False):
            code = formats.inno_script(self.put('setup.exe', fix.inno(fix.script(texts), compressed)))
            self.assertEqual(formats.script_strings(code), texts)   # exact, although letters touch both ends of each
        self.assertEqual(formats.inno_script(self.put('none.exe', fix.inno())), b'')
        wide = b'IFPS' + b'\0' * 28 + struct.pack('<I', 5) + '{app}'.encode('utf-16-le') + b'\0\0'
        self.assertEqual(formats.script_strings(wide), ['{app}'])

    def test_what_a_script_says_about_its_archives(self):
        def call(name, place, *more):
            return ['{src}\\' + name, place, SECRET, '{tmp}\\arc.ini', '{app}', *more]
        names = ['data-1.arc', 'data-2.arc', 'speech.arc']
        calls = [call('data-1.arc', '{app}'), call('data-2.arc', '{app}\\EN'), call('data-2.arc', '{app}\\RU'), call('speech.arc', '{app}\\EN', 'Done'), call('gone.arc', '{app}\\_TEMP')]
        wanted = {'data-1.arc': [''], 'data-2.arc': ['EN', 'RU'], 'speech.arc': ['EN']}
        for turned in (False, True):    # the texts of a call may come in either order
            strings = ['Welcome', *(w for c in calls for w in (c[::-1] if turned else c)), 'Bye']
            plan = formats.script_plan(strings, names)
            self.assertEqual((plan['password'], plan['places'], plan['unsure']), (SECRET, wanted, []), turned)
        two = formats.script_plan([w for c in calls for w in (*c, 'also')], names)
        self.assertIsNone(two['password'])      # two words fit: neither is tried
        self.assertIsNone(formats.script_plan(calls[0], names)['password'])
        self.assertEqual(formats.script_plan(['{app}\\EN', '{src}\\data-1.arc', '{app}\\RU'], names)['unsure'], ['data-1.arc'])
        # the folder before the name and the password after it, as in a real one, with a list of the names further up
        parts = [('data-1.arc', '{app}'), ('data-2.arc', '{app}\\RU'), ('data-2.arc', '{app}\\EN'), ('speech.arc', '{app}\\EN')]
        strings = [*('{src}\\' + n for n in ('data-1.arc', 'data-2.arc', 'speech.arc')), '{tmp}\\logo.png'] * 3
        near, strings = strings, strings + ['Welcome'] * 9
        calls = [w for name, place in parts for w in (place, '{src}\\' + name, '{app}\\_TEMP', '{tmp}\\arc.ini', SECRET)] + ['{tmp}', '{app}\\readme.txt']
        strings += calls
        plan = formats.script_plan(strings, names)
        self.assertEqual((plan['password'], plan['places'], plan['unsure']), (SECRET, {'data-1.arc': [''], 'data-2.arc': ['RU', 'EN'], 'speech.arc': ['EN']}, []))
        self.assertTrue(formats.script_plan(near + calls, names)['unsure'])      # a list right before the calls: not clear, so no guess
        listed = formats.script_plan(['data-1.arc', 'x', '{app}\\EN'] + ['x'] * 9 + ['{code:Place}\\data-2.arc'], names)
        self.assertEqual(listed['places'], {'data-1.arc': ['EN']})
        self.assertEqual(formats.script_plan(['{src}\\data-1.arc', *['x'] * 9, '{app}\\EN'], names)['unsure'], ['data-1.arc'])     # only in a list
        self.assertEqual(formats.script_plan(['{src}\\data-1.arc', *['x'] * 9, '{app}\\unins.exe'], names)['unsure'], [])
        self.assertEqual(formats.script_plan(['nothing'], names), {'password': None, 'places': {}, 'unsure': []})

    def test_a_script_with_a_password_for_each_archive(self):
        names, own = ['data-1.arc', 'data-2.arc', 'data-3.arc'], {'data-1.arc': 'aB3dE1', 'data-2.arc': 'Zx81qq', 'data-3.arc': '74ZIl4'}
        def call(name):
            return ['{app}', own[name], '{app}', '{src}\\' + name]
        between = ['{tmp}', 'd "{app}\\films\\Logo" "{app}\\films\\Logo.mpg"', '{tmp}\\tool.exe', '{app}\\films\\Logo']
        strings = ['Welcome', *call('data-1.arc'), *call('data-1.arc'), *between, *call('data-2.arc'), *call('data-3.arc'), 'Uninstall', '{app}\\Saves']
        plan = formats.script_plan(strings, names)
        self.assertEqual((plan['password'], plan['passwords'], plan['unsure']), (None, own, []))
        self.assertEqual(plan['places'], {name: [''] for name in names})     # and not where the films go in between
        for other in (['aB3dE1'] + ['Zx81qq'] * 2, ['aB3dE1', '{tmp}', '74ZIl4']):       # two archives with one word, or one without: no guess
            strings = [w for name, word in zip(names, other) for w in ('{app}', word, '{app}', '{src}\\' + name)]
            self.assertFalse(formats.script_plan(strings, names).get('passwords'), other)

    def test_msi_names(self):
        folders = {'TARGETDIR': ('', 'SourceDir'), 'ProgramFilesFolder': ('TARGETDIR', '.'), 'GAME': ('ProgramFilesFolder', 'MYGAME~1|My Game'), 'SUB': ('GAME', 'data:src')}
        files = {'f1': ('GAME', 'GAME~1.EXE|The Game.exe'), 'f2': ('SUB', 'a.pak'), 'bad': ('SUB', '..')}
        for wide in (False, True):
            path = self.put('setup.msi', fix.msi(files, folders, wide))
            self.assertEqual(formats.msi_paths(path), {'f1': 'My Game/The Game.exe', 'f2': 'My Game/data/a.pak'})
            with formats.CompoundFile(path) as package:
                self.assertEqual(package.read('Binary.large'), b'large' * 2000)

    def test_a_program_says_its_name(self):
        self.assertEqual(formats.original_name(self.put('a.bin', fix.program(name='Real Name.exe'))), 'Real Name.exe')
        self.assertEqual(formats.original_name(self.put('b.bin', b'\0' * ((1 << 20) - 300) + fix.program(name='Far.exe'))), 'Far.exe')
        self.assertIsNone(formats.original_name(self.put('c.bin', fix.program(name='..\\up.exe'))))
        self.assertIsNone(formats.original_name(self.put('d.bin', fix.program())))

    def test_broken_packages_never_do_more_than_fail(self):
        chance = random.Random(7)
        folders, files = {'TARGETDIR': ('', 'SourceDir'), 'GAME': ('TARGETDIR', 'Game')}, {'f1': ('GAME', 'Game.exe')}
        readers = {formats.advinst_entries: fix.advinst({'a.7z': (b'abc' * 300, True), 'b.ini': (b'x', False)}),
                   formats.inno_script: fix.inno(fix.script(['{app}', SECRET])), formats.msi_paths: fix.msi(files, folders)}
        for reader, good in readers.items():
            for _ in range(250):
                data = bytearray(good)
                for _ in range(chance.randint(1, 6)):
                    data[chance.randrange(len(data) if chance.random() < .5 else 700)] = chance.choice((0, 1, 0x7f, 0xff, chance.randrange(256)))
                if chance.random() < .3:
                    del data[chance.randrange(len(data)):]
                try:
                    reader(self.put('broken', bytes(data)))
                except peel.BROKEN:
                    pass


GAME = fix.program(8192, more=b'the game')


class Chain(Case):
    def repack(self):
        """Every layer of a stacked repack: .zip, RAR with a password, Advanced Installer, 7z, MSI, Inno Setup, FreeArc."""
        texts = [w for name, place in (('data-1.arc', '{app}'), ('data-2.arc', '{app}\\EN'), ('data-2.arc', '{app}\\RU'), ('speech.arc', '{app}\\EN'), ('data-9.arc', '{app}'))
                 for w in ('{src}\\' + name, place, SECRET, '{tmp}\\arc.ini')]
        inner = fix.inno(fix.script(['Welcome', *texts, 'Bye']))
        package = fix.msi({'setup_xe': ('AI', 'Data_xe.bin'), 'sums': ('AI', 'CheckSums_xe.txt')}, {'TARGETDIR': ('', 'SourceDir'), 'AI': ('TARGETDIR', 'setup')})
        wrapper = fix.advinst({'FILES.7z': (b'7z\xbc\xaf\x27\x1c tools', True), 'Game-EXE.7z': (b'7z\xbc\xaf\x27\x1c game', True), 'Setup.ini': (b'x', False)})
        self.tools({
            'Step 2 - Extract Setup.rar': {'tool': 'unar', 'password': '123', 'files': {'Step 3 - Setup.exe': wrapper}},
            'FILES.7z': {'tool': '7z', 'files': {'NSudo.exe': b'MZ', 'Run.vbs': b'x'}},
            'Game-EXE.7z': {'tool': '7z', 'files': {'Game-EXE.msi': package}},
            'Game-EXE.msi': {'tool': '7z', 'files': {'setup_xe': inner, 'sums': b'Setup.exe', '!File': b'table'}},
            'Data_xe.bin': {'tool': 'innoextract', 'files': {}},
            'data-1.arc': {'tool': 'go-unarc', 'password': SECRET, 'files': {'Game.exe': GAME, 'ui/a.txt': b'first'}},
            'data-2.arc': {'tool': 'go-unarc', 'password': SECRET, 'files': {'voice/common.txt': b'common', 'voice/hello.txt': b'?'}},
            'speech.arc': {'tool': 'go-unarc', 'password': SECRET, 'files': {'voice/hello.txt': b'hello'}},
        })
        return {'Game/Step 0 - Runtimes.rar': b'Rar!\x1a\x07\x01\x00 runtimes', 'Game/Step 1 - Disable Defender.rar': b'Rar!\x1a\x07\x01\x00 decoy',
                'Game/Step 2 - Extract Setup.rar': b'Rar!\x1a\x07\x01\x00 setup', 'Game/wrar591.exe': fix.program(more=b'Rar!\x1a\x07'), 'Game/Password.txt': b'123\r\n',
                'Game/Redist/setup.exe': fix.inno(), 'Game/data-1.arc': fix.freearc(), 'Game/data-2.arc': fix.freearc(), 'Game/speech.arc': fix.freearc()}

    WHOLE = {'Game.exe': GAME, 'ui/a.txt': b'first', 'EN/voice/common.txt': b'common', 'EN/voice/hello.txt': b'hello', 'RU/voice/common.txt': b'common', 'RU/voice/hello.txt': b'?'}

    def test_every_layer_of_a_repack_in_a_zip(self):
        got = self.peel(self.zip('repack.zip', self.repack()))
        self.assertEqual(tree(got), self.WHOLE)
        self.assertEqual(self.calls('unar')[0][-1].split('/')[-1], 'Step 2 - Extract Setup.rar')   # not the steps that prepare Windows
        self.assertFalse([p for p in tree(self.work) if 'Defender' in p])       # never even written
        self.assertFalse([c for tool in ('7z', 'go-unarc', 'innoextract') for c in self.calls(tool) if SECRET in ' '.join(c)])
        everything = json.dumps(self.said + self.peeler.trail)
        self.assertNotIn(SECRET, everything)
        self.assertIn('Unpacking speech.arc', everything)
        self.assertEqual([t.split(' (')[0] for t in self.peeler.trail], ['repack.zip', 'Step 2 - Extract Setup.rar', 'Step 3 - Setup.exe', 'Game-EXE.7z', 'Game-EXE.msi',
                                                                       'Data_xe.bin', 'data-1.arc', 'data-2.arc', 'speech.arc'])

    def test_the_persons_folder_is_only_read(self):
        place = self.folder('mine', self.repack())
        before = tree(place)
        self.assertEqual(tree(self.peel(place)), self.WHOLE)
        self.assertEqual(tree(place), before)

    def test_a_disc_image_with_an_installer_and_volumes(self):
        self.tools({'Data_so.bin': {'tool': '7z', 'files': {'setup.exe': fix.inno(), 'data0.bin': fix.freearc(False), 'autorun.inf': b'x', 'Support/DirectX/dxwebsetup.exe': fix.program()}},
                    'setup.exe': {'tool': 'innoextract', 'files': {'app/Game.exe': GAME}},
                    'data0.bin': {'tool': 'go-unarc', 'files': {'Asset/level.pak': b'level'}}})
        self.assertEqual(tree(self.peel(self.zip('g.zip', {'G/Data_so.bin': fix.disc(), 'G/Step 2 - x.rar': b'Rar!\x1a\x07\x01\x00'}))), {'Game.exe': GAME, 'Asset/level.pak': b'level'})

    def test_an_ordinary_installer_and_one_with_a_password(self):
        self.tools({'setup.exe': {'tool': 'innoextract', 'password': 'pw 1', 'files': {'app/Game.exe': GAME}}})
        place = self.put('dl/setup.exe', fix.inno())
        self.assertIn('Password.txt', self.stops('password', place))
        self.put('dl/readme.txt', b'Password: of something else')   # beside a file added by itself, only Password.txt counts
        self.stops('password', place)
        self.put('dl/Password.txt', b'pw 1')
        self.assertEqual(tree(self.peel(place)), {'Game.exe': GAME})
        self.assertNotIn('pw 1', json.dumps(self.calls('innoextract')))    # where other programs could see it

    def test_installers_that_innoextract_was_not_made_for(self):
        place = self.put('dl/setup.exe', fix.inno(fix.script(['{app}'])))
        self.tools({'setup.exe': {'tool': 'innoextract', 'strange': 'new', 'files': {'app/Game.exe': GAME}}})
        self.assertEqual(tree(self.peel(place)), {'Game.exe': GAME})
        self.tools({'setup.exe': {'tool': 'innoextract', 'strange': 'changed', 'files': {'app/Game.exe': GAME}}})
        self.assertNotIn('damaged', self.stops('shape', place))

    GROUPS = [('Program Files', '<TARGETDIR>', '', '', [('', 'Game.exe', len(GAME), True), ('', 'big.dat', 3, False)]),
              ('<Support>Script', '<SUPPORTDIR>\\{1}', '', '', [('', 'setup.inx', 5, True)]),
              ('French Voices', '<TARGETDIR>\\Sound', '', '0c0c;040c', [('', 'voice.big', 2, True)]),
              ('English Voices', '<TARGETDIR>\\Sound', '', '0013;0009', [('', 'voice.big', 2, True)]),
              ('Films', '<TARGETDIR>\\Video', 'VIDEO\\CINE', '', [('more', 'a.bik', 4, False), ('', 'gone.bik', 9, False)]),
              ('Empty', '<TARGETDIR>', '', '', [])]

    def disc(self, header):
        return {'GAME.EXE': fix.program(), 'setup.exe': fix.program(more=b'InstallShield'), 'data1.cab': b'ISc(' + b'\0' * 64, 'data1.hdr': header, 'data2.cab': b'ISc(' + b'\0' * 64,
                'Crack/game.exe': fix.program(), 'BIG.DAT': b'big', 'Video/Cine/More/A.BIK': b'film'}

    def test_an_installshield_disc_is_put_together_as_its_installer_would(self):
        disc = self.disc(fix.installshield(self.GROUPS))
        cabinet = {'tool': 'unshield', 'files': {'Program_Files/Game.exe': GAME, '_Support_Script/setup.inx': b'x', 'French_Voices/voice.big': b'fr', 'English_Voices/voice.big': b'en'}}
        whole = {'Game.exe': GAME, 'BIG.DAT': b'big', 'Sound/voice.big': b'en', 'Video/more/A.BIK': b'film'}
        self.tools({'Data_so.bin': {'tool': '7z', 'files': disc}, 'data1.cab': cabinet})
        self.assertEqual(tree(self.peel(self.zip('g.zip', {'G/Data_so.bin': fix.disc()}))), whole)
        self.assertIn('1 files that belong to the game are not on this disc, such as Video/gone.bik.', self.peeler.trail)
        place = self.folder('disc', disc)
        self.assertTrue(peel.packed(place))
        self.assertEqual(tree(self.peel(place)), whole)
        self.assertEqual(tree(place), disc)

    def test_an_installshield_disc_that_is_not_clear_or_not_safe(self):
        cabinet = {'data1.cab': {'tool': 'unshield', 'files': {'Program_Files/Game.exe': GAME}}}
        self.tools(cabinet)
        for i, header in enumerate((b'ISc(' + b'\0' * 64, fix.installshield(self.GROUPS, 0x1005000), fix.installshield([('A', 'nowhere', '', '', [('', 'a', 1, True)])]),
                                    fix.installshield(self.GROUPS)[:0x480], fix.installshield([self.GROUPS[1]]))):
            self.stops('shape', self.folder(f'unknown{i}', self.disc(header)))
        self.stops('unsafe', self.folder('out', self.disc(fix.installshield([('Program Files', '<TARGETDIR>\\..\\..', '', '', [('', 'Game.exe', 4, True)])]))))
        self.stops('unsafe', self.folder('out2', self.disc(fix.installshield([('A', '<TARGETDIR>', '', '', [('..\\..', 'big.dat', 4, False)])]))))
        self.assertFalse(peel.packed(self.folder('played', {'Game.exe': GAME, 'old/data1.cab': b'ISc(' + b'\0' * 64})))

    def test_one_language_is_chosen(self):
        def names(*languages):
            return [g['name'] for g in formats.in_one_language([{'name': i, 'languages': set(l)} for i, l in enumerate(languages)])]
        self.assertEqual(names((), (0x40c,), (0x809,), (0x409,)), [0, 2, 3])
        self.assertEqual(names((0x407,), (), (0x40c,), (0x807,)), [0, 1, 3])
        self.assertEqual(names((), ()), [0, 1])

    def test_tools_are_found_where_the_advice_puts_them(self):
        home = self.folder('home', {'.local/bin/sfextract': b'#!/bin/sh\n', 'go/bin/unarc': b'#!/bin/sh\n'})
        for name in ('.local/bin/sfextract', 'go/bin/unarc'):
            os.chmod(os.path.join(home, name), 0o755)
        ask = 'import sys; sys.path.insert(0, sys.argv[1]); import peel; print(peel.find_tool("sfextract"), peel.find_tool("go-unarc"))'
        env = {'HOME': home, 'PATH': '/usr/bin:/bin'}
        said = subprocess.run([sys.executable, '-B', '-c', ask, os.path.dirname(peel.__file__)], env=env, capture_output=True, text=True).stdout
        found = said.split()
        for path, own in zip(found, ('.local/bin/sfextract', 'go/bin/unarc')):
            self.assertTrue(path == os.path.join(home, own) or path.startswith(peel.PLACES[:3]), said)    # this Mac may have its own

    def test_setup_factory(self):
        self.tools({'Data_xe.bin': {'tool': 'sfextract', 'files': {'%AppFolder%/Game.exe': GAME, '%AppFolder%/data/a': b'a', 'irsetup.dat': b'x'}}})
        self.assertEqual(tree(self.peel(self.folder('mine', {'Data_xe.bin': fix.setup_factory()}))), {'Game.exe': GAME, 'data/a': b'a'})

    def test_a_program_under_a_data_files_name(self):
        named = fix.program(name='Real.exe')
        place = self.folder('mine', {'Data_xe.bin': named, 'data.ras': b'data', 'helper.dll': fix.program(dll=True)})
        self.assertEqual(set(tree(self.peel(place))), {'Real.exe', 'data.ras', 'helper.dll'})
        self.assertEqual(set(tree(place)), {'Data_xe.bin', 'data.ras', 'helper.dll'})
        steps = {'Step 0 - Runtimes.rar': b'Rar!\x1a\x07\x01\x00', 'Disable Defender.zip': b'x', 'wrar591.exe': fix.program(), 'cheats.dat': b'x'}
        package = self.folder('package', {'Data_xe.bin': named, 'Password.txt': b'1', **steps})
        self.assertEqual(set(tree(self.peel(package))), {'Real.exe', 'Password.txt', 'cheats.dat'})
        self.assertEqual(set(tree(package)), {'Data_xe.bin', 'Password.txt', *steps})
        plain = self.folder('plain', {'Data_xe.bin': fix.program(), 'CheckSums_xe.txt': b'Main.exe\r\n'})
        self.assertIn('Main.exe', tree(self.peel(plain)))
        alone = self.put('alone/Data_xe.bin', named)
        self.put('alone/private.txt', b'not part of it')
        self.assertEqual(set(tree(self.peel(alone))), {'Real.exe'})

    def test_a_package_with_its_cabinets_beside_it(self):
        package = fix.msi({'f1': ('GAME', 'Game.exe'), 'f2': ('GAME', 'a.cab')}, {'GAME': ('', 'Game')}, cabinets=('#in.cab', 'Data1.cab'))
        self.tools({'setup.msi': {'tool': '7z', 'files': {'in.cab': fix.cabinet(), '!File': b'x'}}, 'in.cab': {'tool': '7z', 'files': {'f1': GAME}},
                    'data1.cab': {'tool': '7z', 'files': {'f2': fix.cabinet()}}})
        place = self.folder('dl', {'setup.msi': package, 'data1.cab': fix.cabinet(), 'other.cab': fix.cabinet()})  # other.cab is not its own
        self.assertEqual(formats.msi_cabinets(os.path.join(place, 'setup.msi')), {'in.cab', 'data1.cab'})
        self.assertEqual(tree(os.path.join(self.peel(os.path.join(place, 'setup.msi')), 'files')), {'Game/Game.exe': GAME, 'Game/a.cab': fix.cabinet()})

    def test_volumes_beside_a_loose_game(self):
        self.tools({'data.arc': {'tool': 'go-unarc', 'files': {'data/a': b'a'}}})
        place = self.folder('mine', {'Game.exe': GAME, 'data.arc': fix.freearc(False), 'data/b': b'b'})
        self.assertEqual({k: v for k, v in tree(self.peel(os.path.relpath(place))).items() if k != 'data.arc'}, {'Game.exe': GAME, 'data/a': b'a', 'data/b': b'b'})
        self.assertEqual(set(tree(place)), {'Game.exe', 'data.arc', 'data/b'})
        elsewhere = self.folder('elsewhere', {'x': b'x'})
        shutil.rmtree(os.path.join(place, 'data'))
        os.symlink(elsewhere, os.path.join(place, 'data'))
        self.stops('unsafe', place)
        self.assertEqual(set(tree(elsewhere)), {'x'})       # not through the link

    def test_sounds_that_come_as_a_difference_to_another_file(self):
        arc = fix.freearc(False)
        diff = difference(b'OggS and so on', [(0, len(arc), 0)], arc, [(len(arc), 0, b'')])
        self.tools({'x.7z': {'tool': '7z', 'files': {'Game.exe': GAME, 'inner.pack': b'OggS and so on', 'inner.pack.x5': diff, 'data/a': b'a'}},
                    'inner.pack': {'tool': 'go-unarc', 'files': {'data/sounds.bank': b'FSB5'}}})
        place = self.put('x.7z', b'7z\xbc\xaf\x27\x1c')
        self.assertEqual(tree(self.peel(place)), {'Game.exe': GAME, 'data/a': b'a', 'data/sounds.bank': b'FSB5'})
        self.tools({'x.7z': {'tool': '7z', 'files': {'Game.exe': GAME, 'a.dat': b'before', 'a.dat.hdiff': difference(b'before', [(0, 1, 2)], b'+!', [(4, 0, b'')])}}})
        self.assertEqual(tree(self.peel(place)), {'Game.exe': GAME, 'a.dat': b'+be!'})
        self.tools({'x.7z': {'tool': '7z', 'files': {'Game.exe': GAME, 'a.dat': b'before', 'a.dat.hdiff': difference(b'before', [(0, 1, 9)], b'+!', [(11, 0, b'')])}}})
        self.assertIn('a.dat.hdiff is damaged', self.stops('damaged', place))

    def test_what_counts_as_packed(self):
        yes = [{'g/setup.exe': fix.inno()}, {'Data.bin': fix.disc()}, {'x.7z': b'7z\xbc\xaf\x27\x1c'}, {'Data_xe.bin': fix.program()}, {'a.msi': fix.compound({'x': b'y'})}]
        no = [{'Game.exe': GAME, 'unins000.exe': fix.inno()}, {'Game.exe': GAME, 'x.7z': b'7z\xbc\xaf\x27\x1c'}, {'setup.exe': fix.program()}, {'readme.txt': b'hello'},
              {'mod.pk3': b'PK\x03\x04' + b'\0' * 40}, {'Step 1 - Disable Defender.rar': b'Rar!\x1a\x07\x01\x00'}, {}]
        for i, files in enumerate(yes + no):
            os.makedirs(os.path.join(self.base, f'f{i}'))
            self.assertEqual((peel.packed(self.folder(f'f{i}', files)), peel.packed(self.zip(f'z{i}.zip', files))), (i < len(yes),) * 2, sorted(files))

    def test_several_packages_are_not_guessed_at(self):
        self.tools({})
        self.assertIn('a.7z, b.7z', self.stops('shape', self.folder('mine', {'a.7z': b'7z\xbc\xaf\x27\x1c', 'b.7z': b'7z\xbc\xaf\x27\x1c'})))


class Safety(Case):
    SEVEN = b'7z\xbc\xaf\x27\x1c'

    def one(self, files=None, **more):
        """A .7z that a stand-in for 7z opens."""
        self.tools({'game.7z': dict({'tool': '7z', 'files': files or {'Game.exe': GAME}}, **more)})
        return self.folder('mine', {'game.7z': self.SEVEN})

    def test_names_that_lead_out_of_the_folder(self):
        for name in ('../out.exe', '/etc/out.exe', '..\\out.exe', 'C:\\out.exe', 'a/../../out.exe'):
            self.assertIn('outside', self.stops('unsafe', self.zip('z.zip', {name: b'x', 'Setup.7z': self.SEVEN})), name)
            self.assertIn('outside', self.stops('unsafe', self.one({name: b'x'})), name)
            self.assertEqual({c[0] for c in self.calls('7z')}, {'l'})      # listed, never unpacked
    
    def test_links(self):
        path = self.zip('z.zip', {'Setup.7z': self.SEVEN})
        with zipfile.ZipFile(path, 'a') as z:
            link = zipfile.ZipInfo('data')
            link.create_system, link.external_attr = 3, 0o120777 << 16
            z.writestr(link, '/etc')
        self.assertIn('link', self.stops('unsafe', path))
        self.assertIn('link', self.stops('unsafe', self.one(link=True)))     # one that the tool did not list

    def test_a_tool_cannot_write_elsewhere(self):
        out = os.path.join(self.base, 'escaped')
        self.assertTrue(confined.works(), 'sandbox-exec does not work here')
        self.stops('damaged', self.one(escape=out))
        self.assertFalse(os.path.exists(out))

    def test_a_tool_reaches_nothing_but_the_package(self):
        listener = socket.create_server(('127.0.0.1', 0))
        self.addCleanup(listener.close)
        private = self.put('Documents/private.txt', b'mine')
        tries = {'a private file': ('read', private), 'the home folder': ('list', self.base), 'a folder beside the package': ('list', os.path.join(self.base, 'mine/more')),
                 'a file outside': ('write', os.path.join(self.base, 'Documents/new')), 'a file beside the package': ('write', os.path.join(self.base, 'mine/new')),
                 'the package': ('write', os.path.join(self.base, 'mine/game.7z')), 'itself': ('write', os.path.join(self.base, 'tools/7z')),
                 'the network': ('connect', listener.getsockname()[1]), 'a shell': ('start', ['/bin/sh', '-c', 'true']), 'the opener': ('start', ['/usr/bin/open', '-R', private]),
                 'the Finder': ('service', 'com.apple.coreservices.launchservicesd'), 'Apple events': ('service', 'com.apple.coreservices.appleevents'), 'the clipboard': ('service', 'com.apple.pasteboard.1'),
                 'another program instead': ('become', ['/usr/bin/open', '-R', private])}
        allowed = {'the volume beside it': ('read', os.path.join(self.base, 'mine/game.002'))}
        place = self.one(tries={**allowed, **tries})
        self.put('mine/game.002', b'second')
        self.put('mine/more/x', b'x')
        came = json.loads(tree(self.peel(place))['came.json'])
        self.assertEqual(came, {**dict.fromkeys(tries, 'PermissionError'), 'the volume beside it': 'done'})
        self.assertEqual(tree(place), {'game.7z': self.SEVEN, 'game.002': b'second', 'more/x': b'x'})
        # The same tool not shut in: so it is the sandbox that stopped it. Without the two that would show on the screen, and those that write.
        free = {name: what for name, what in tries.items() if what[0] not in ('become', 'write') and name != 'the opener'}
        self.one(tries=free)
        os.makedirs(os.path.join(self.base, 'free'))
        subprocess.run([os.path.join(self.base, 'tools/7z'), 'x', '-o' + os.path.join(self.base, 'free'), os.path.join(place, 'game.7z')], check=True, env=dict(os.environ, TMPDIR=self.base))
        self.assertEqual(json.loads(tree(os.path.join(self.base, 'free'))['came.json']), dict.fromkeys(free, 'done'))

    def test_a_program_that_is_no_script_is_shut_in_too(self):
        out = self.folder('out', {'x': b''})
        package, private = self.put('mine/a.txt', b'package'), self.put('private.txt', b'mine')

        def run(program, *options):
            r = subprocess.run(confined.command(confined.Tool(program), options, package, out, out), stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            return r.returncode, r.stdout
        self.assertEqual(run('/bin/cat', package), (0, 'package'))
        for command in (('/bin/cat', private), ('/bin/ls', self.base), ('/bin/cp', package, self.base + '/new'), ('/usr/bin/env', '/bin/sh', '-c', 'echo in'), ('/usr/bin/env', '/usr/bin/open', '-R', private)):
            code, said = run(*command)
            self.assertNotEqual((code, 'permitted' in said), (0, False), command)
            self.assertIn('not permitted', said, command)
        self.assertEqual(run('/bin/cp', package, out + '/new')[0], 0)

    def test_without_the_sandbox_no_tool_is_run(self):
        with mock.patch.object(confined, 'works', return_value=False):
            words = self.stops('tool', self.one())
            self.assertIn('did not open game.7z', words)
            self.assertIn('add its folder', words)
            self.assertFalse(os.path.exists(os.path.join(self.peeler.temporary, 'calls')))
            self.assertEqual(tree(self.peel(self.zip('plain.zip', {'Game.exe': GAME}))), {'Game.exe': GAME})     # Homeport's own reader needs none

    def test_sandbox_exec_is_tried_before_it_is_trusted(self):
        for rules in ('(version 1)(allow default)', '(version 1)(no such rule)', '(version 1)(deny default)'):  # lets everything through, is not understood, lets nothing through
            with mock.patch.object(confined, 'RULES', rules):
                self.assertFalse(confined.works.__wrapped__(), rules)
        with mock.patch.object(confined, 'SANDBOX', '/usr/bin/not-there'):
            self.assertFalse(confined.works.__wrapped__())

    def test_a_script_that_is_not_known_is_not_run(self):
        place = self.one()
        with open(os.path.join(self.base, 'tools/7z'), 'w') as f:
            f.write('#!/bin/sh\necho more\nexec "/bin/ls" "$@"\n')
        self.assertIn('does not start', self.stops('tool', place))
        with open(os.path.join(self.base, 'tools/7z'), 'w') as f:
            f.write('#!/bin/bash\nexec "/bin/ls" "$@"\n')      # as Homebrew writes them: the program is started without the shell
        self.assertEqual(confined.Tool(os.path.join(self.base, 'tools/7z')).start, ['/bin/ls'])

    def test_a_tool_that_takes_all_memory(self):
        self.assertIn('memory', self.stops('memory', self.one(swells=400), memory=200 << 20))
        self.assertEqual(self.peeler.active, set())
        self.assertGreater(confined.memory(os.getpid()), 1 << 20)

    def test_the_memory_of_a_tool_is_the_player_s_to_set(self):
        """Usually a quarter of this Mac's, 4 GB at least and half of it at most. HOMEPORT_PEEL_MEMORY sets it in MB, and whatever it says, there is a limit that this Mac can bear."""
        def memory(said, mac=16 << 30):
            with mock.patch.dict(os.environ, {} if said is None else {'HOMEPORT_PEEL_MEMORY': said}), \
                    mock.patch.object(os, 'sysconf', side_effect=lambda name: {'SC_PAGE_SIZE': 16384, 'SC_PHYS_PAGES': mac // 16384}[name]):
                return peel.Limits().memory >> 20
        usual, least = 4096, 512
        for said, given in ((None, usual), ('4096', 4096), ('1024', 1024), ('512', 512), (' 3000 ', 3000), ('', usual), ('lots', usual), ('2.5', usual), ('4 GB', usual), ('nan', usual),
                            ('0', least), ('1', least), ('-1', least), ('-99999999999999999999', least), ('99999', 16384), ('9' * 30, 16384), ('9' * 5000, None)):
            got = memory(said)
            self.assertIn(got, (usual, 16384) if given is None else (given,), said and said[:40])   # newer Pythons do not read a number that long
        self.assertEqual((memory('999999', 256 << 30), memory('999999', 18 << 30), memory('9999', 256 << 20)), (65536, 18432, least))
        with mock.patch.dict(os.environ, HOMEPORT_PEEL_MEMORY='4096'):
            self.assertEqual((peel.Limits(memory=5).memory, peel.Limits(files=3).memory), (5, 4 << 30))    # what a caller says goes first
            self.assertEqual(peel.Peeler(os.path.join(self.base, 'one')).limits.memory, 4 << 30)
        self.assertEqual(peel.Peeler(os.path.join(self.base, 'two')).limits.memory, peel.usual_memory())
        for whole, limit in ((8, 4), (16, 4), (18, 4), (24, 6), (64, 16)):
            with mock.patch.object(peel, 'most_memory', return_value=whole << 30):
                self.assertEqual(peel.usual_memory(), limit << 30)

    def test_the_setting_is_named_when_more_memory_could_help(self):
        place = self.one(swells=400)
        said = self.stops('memory', place, memory=200 << 20)
        for words in ('200 MB', '"Memory for unpacking"', '"Making games"', 'may be damaged', peel.size_words(peel.most_memory())):
            self.assertIn(words, said)
        with open(os.path.join(ROOT, 'app/window/WorkloadRows.swift')) as rows, open(os.path.join(ROOT, 'app/window/Preferences.swift')) as settings:
            self.assertTrue('row("Memory for unpacking"' in rows.read() and 'part("Making games")' in settings.read())     # the window calls them that
        with mock.patch.object(peel, 'most_memory', return_value=200 << 20):    # there is no more to give
            said = self.stops('memory', place, memory=200 << 20)
        self.assertIn('may be damaged', said)
        self.assertNotIn('Memory for unpacking', said)

    def test_an_installer_that_leaves_files_out(self):
        place = self.put('dl/setup.exe', fix.inno())
        files = {'app/Game.exe': GAME, 'app/data.pak': b'data'}
        for how in ({'lacks': ['app/data.pak']}, {'warns': 'Warning: Encryption header checksum mismatch!'}, {'warns': 'Warning: Checksum mismatch:\n actual: 1'},
                    {'warns': 'Warning: Output checksum mismatch for app/data.pak:'}, {'warns': 'Warning: Incomplete multi-part files'}):
            self.put('dl/Password.txt', b'')
            self.tools({'setup.exe': {'tool': 'innoextract', 'files': files, **how}})
            self.stops('password' if 'lacks' in how else 'damaged', place)
        self.put('dl/Password.txt', b'pw')      # with one it still leaves it out
        self.tools({'setup.exe': {'tool': 'innoextract', 'files': files, 'lacks': ['app/data.pak']}})
        self.stops('password', place)
        self.tools({'setup.exe': {'tool': 'innoextract', 'files': files, 'warns': 'Warning: Unexpected data while converting from CP1252 to UTF-8.'}})
        self.assertEqual(tree(self.peel(place)), {'Game.exe': GAME, 'data.pak': b'data'})
        for name in ('../out.exe', 'app/../../out.exe', '/etc/out.exe'):
            self.tools({'setup.exe': {'tool': 'innoextract', 'files': {name: b'x'}}})
            self.assertIn('outside', self.stops('unsafe', place))
            self.assertTrue(all('--list' in c for c in self.calls('innoextract')))

    def test_what_an_installer_puts_into_the_player_s_folders(self):
        """Files with a place of their own, and an archive of the game's that it hands to 7-Zip, as that of Rigs of Rods does. 7-Zip out of the
        installer is never run."""
        run = 'x -aos -o"{userdocs}\\My Game 1" "{app}\\skeleton.zip"'
        with open(self.zip('skeleton.zip', {'cache/empty': b'', 'config/a.cfg': b'a'}), 'rb') as f:
            skeleton = f.read()
        files = {'app/Game.exe': GAME, 'app/skeleton.zip': skeleton, 'userappdata/My Game/b.cfg': b'b'}
        for words, found in ((run.encode(), True), (run.encode('utf-16le'), True), (run.replace('My Game 1', '..\\..\\x').encode(), False), (run.replace('skeleton', 'gone').encode(), False),
                             (run.replace('{userdocs}', '{win}').encode(), False), (run.replace('{app}', '{tmp}').encode(), False)):
            place = self.put('dl/setup.exe', fix.inno(b'{tmp}\\7za.exe;\0\0\0' + words + b'\0'))
            self.tools({'setup.exe': {'tool': 'innoextract', 'files': files}})
            made = tree(self.peel(place))
            wanted = {'Game.exe': GAME, 'skeleton.zip': skeleton, 'Homeport player files/AppData/My Game/b.cfg': b'b'}
            if found:
                wanted.update({'Homeport player files/Documents/My Game 1/cache/empty': b'', 'Homeport player files/Documents/My Game 1/config/a.cfg': b'a'})
            self.assertEqual(made, wanted, words)
        self.assertEqual(formats.inno_unpacks(self.put('a.exe', fix.inno(run.encode()))), [('skeleton.zip', 'userdocs', 'My Game 1')])
        self.assertEqual(formats.inno_unpacks(self.put('b.exe', fix.program())), [])

    def test_too_many_files_or_bytes(self):
        self.stops('size', self.zip('many.zip', {**{f'f{i}': b'' for i in range(6)}, 'x.7z': self.SEVEN}), files=5)
        self.stops('size', self.zip('large.zip', {'f': b'x' * 5000, 'x.7z': self.SEVEN}), bytes=4000)
        self.assertEqual(tree(self.work), {})       # both were refused before anything was written
        self.stops('size', self.one({f'f{i}': b'' for i in range(6)}), files=5)
        self.assertEqual({c[0] for c in self.calls('7z')}, {'l'})
        self.stops('size', self.one(floods=True, says=10), bytes=2000000)      # it listed 10 bytes and writes 10 MB
        self.assertLess(sum(map(len, tree(self.work).values())), 9000000)       # stopped on the way
        self.stops('size', self.one({f'f{i}': b'x' * 900 for i in range(3)}, says=10), bytes=2000)   # too quick for that: seen at the end

    def test_a_zip_that_holds_more_than_it_says(self):
        path = self.zip('bomb.zip', {'big.7z': self.SEVEN + b'\0' * 100000})
        with open(path, 'rb') as f:
            data = f.read().replace(struct.pack('<I', 100006), struct.pack('<I', 100))
        self.stops('damaged', self.put('bomb.zip', data))
        self.assertLessEqual(max([len(d) for d in tree(self.work).values()] or [0]), 100)

    def test_no_room_on_the_disk(self):
        self.assertIn('free', self.stops('room', self.zip('z.zip', {'x.7z': self.SEVEN}), spare=1 << 60))
        self.stops('room', self.one(), spare=1 << 60)
        self.assertEqual({c[0] for c in self.calls('7z')}, {'l'})

    def test_a_missing_tool_is_named(self):
        place = self.one()
        os.remove(os.path.join(self.base, 'tools/7z'))
        self.tools({'game.7z': {'tool': 'unar', 'files': {'Game.exe': GAME}}}, tools=('unar', 'lsar'))
        self.assertEqual(tree(self.peel(place)), {'Game.exe': GAME})    # another one may do
        shutil.rmtree(os.path.join(self.base, 'tools'))
        words = self.stops('tool', place)
        self.assertIn('free tool 7z', words)
        self.assertIn('brew install sevenzip', words)
        for name, data, tool in (('a.bin', fix.setup_factory(), 'sfextract'), ('b.bin', fix.inno(), 'innoextract'), ('c.bin', fix.freearc(), 'go-unarc')):
            self.put('p/Password.txt', b'x')
            self.assertIn(tool, self.stops('tool', self.put('p/' + name, data)))

    def test_passwords_are_used_once_and_never_shown(self):
        place = self.one(password=SECRET)
        words = self.stops('password', place)
        self.assertIn('"game.7z: the password"', words)
        self.assertEqual([c for c in self.calls('7z') if c[0] == 'x'], [])
        self.put('mine/Password.txt', b'wrong-one')
        words = self.stops('password', place)
        self.assertIn('not the right one', words)
        self.assertNotIn('wrong-one', words + json.dumps(self.said + self.peeler.trail))
        self.assertEqual(len([c for c in self.calls('7z') if c[0] == 'x']), 1)
        self.put('mine/Password.txt', b'Password: 1\nPassword: 2')
        self.assertIn('more than one', self.stops('password', place))
        self.assertEqual([c for c in self.calls('7z') if c[0] == 'x'], [])
        self.put('mine/Password.txt', f'Password: 1\ngame.7z: {SECRET}'.encode())
        self.assertEqual(tree(self.peel(place)), {'Game.exe': GAME})
        os.remove(os.path.join(place, 'Password.txt'))
        os.makedirs(os.path.join(self.base, 'noted'))
        self.assertEqual(tree(peel.Peeler(os.path.join(self.base, 'noted'), note=SECRET.encode()).peel(place)), {'Game.exe': GAME})

    def test_what_a_tool_says_is_shown_without_the_password(self):
        os.makedirs(self.work)
        peeler = peel.Peeler(self.work)
        peeler.secrets = {'12', '1234'}
        self.assertEqual(peeler.clean(f'cannot  use 1234\n in {peeler.work}/x'), 'cannot use ... in /x')
        peeler.secrets = {os.path.basename(peeler.work)[:2]}  # also when it is a part of the folder's name
        self.assertEqual(peeler.clean(f'in {peeler.work}/x'), 'in /x')

    def test_a_tool_that_never_ends(self):
        for when in ('list', 'unpack'):
            began = time.monotonic()
            self.assertIn('did not finish', self.stops('slow', self.one(hang=when), seconds=1.5))
            self.assertLess(time.monotonic() - began, 8)
            self.assertEqual(self.peeler.active, set())

    def test_stopping_homeport_ends_the_tool_and_leaves_nothing(self):
        place, inside = self.one(hang='unpack'), os.path.join(self.base, 'temporary')
        os.makedirs(inside)
        env = dict(os.environ, TMPDIR=inside, HOMEPORT_PROCESS_GROUP='1')
        process = subprocess.Popen([sys.executable, '-B', os.path.join(ROOT, 'app/make_game.py'), 'make', place, os.path.join(self.base, 'apps')],
                                   env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, start_new_session=True)
        try:
            until, child = time.monotonic() + 15, ''
            while time.monotonic() < until and not child:
                time.sleep(.05)
                child = subprocess.run(['/usr/bin/pgrep', '-f', self.base + '/tools/7z x'], stdout=subprocess.PIPE, text=True).stdout.strip()
            self.assertTrue(child, 'the tool did not start')
            self.assertTrue(os.listdir(inside))
            os.kill(process.pid, signal.SIGTERM)
            said = process.communicate(timeout=10)[0]
            self.assertEqual(process.returncode, 2, said)
            self.assertEqual(subprocess.run(['/bin/ps', '-p', child.split()[0]], stdout=subprocess.PIPE).returncode, 1, 'the tool still runs')
            self.assertEqual([n for n in os.listdir(inside) if n.startswith('homeport-')], [])
        finally:
            if process.poll() is None:
                os.killpg(process.pid, signal.SIGKILL)
                process.wait()


class Making(Case):
    """make_game.py with the chain in it."""
    FOUND = [{'kind': 'processor', 'what': '32-bit x86', 'state': 'works', 'more': ''}]

    def make(self, place, recipes=(), wanted=None, **more):
        lines, made = [], []

        def make_app(recipe, root, exe, work, anyway, support):
            made.append((recipe['id'], tree(root)))
            return exe
        with mock.patch.object(make_game, 'recipes', return_value=list(recipes)), mock.patch.object(make_game, 'findings', return_value=self.FOUND), \
                mock.patch.object(make_game, 'say', side_effect=lambda **what: lines.append(what)), mock.patch.object(make_game, 'make_app', make_app), \
                mock.patch.object(make_game, 'put', return_value='app'), mock.patch.object(tempfile, 'tempdir', self.base):
            problem = None
            try:
                make_game.make(place, os.path.join(self.base, 'apps'), wanted, **more)
            except make_game.Problem as p:
                problem = p
        self.assertEqual([n for n in os.listdir(self.base) if n.startswith('homeport-')], [])
        return problem, made, next((l['checked'] for l in lines if 'checked' in l), None), lines

    def test_a_listed_game_in_an_installer_is_made(self):
        self.tools({'setup.exe': {'tool': 'innoextract', 'files': {'app/bin/Game.exe': GAME, 'app/data/a': b'a'}}})
        recipe = {'id': 'demo', 'title': 'Demo', 'program': {'path': 'bin/Game.exe', 'sha256': hashlib.sha256(GAME).hexdigest(), 'version': '1'}}
        for place in (self.put('mine/setup.exe', fix.inno()), os.path.join(self.base, 'mine'), self.zip('g.zip', {'setup.exe': fix.inno()})):
            problem, made, _, lines = self.make(place, [recipe])
            self.assertIsNone(problem)
            self.assertEqual(made, [('demo', {'bin/Game.exe': GAME, 'data/a': b'a'})])
            self.assertTrue(any('setup.exe' in t for l in lines for t in l.get('peeled', [])))

    def test_the_second_time_nothing_is_unpacked(self):
        self.tools({'setup.exe': {'tool': 'innoextract', 'files': {'app/bin/Game.exe': GAME, 'app/data/a': b'a'}}})
        recipe = {'id': 'demo', 'title': 'Demo', 'program': {'path': 'bin/Game.exe', 'sha256': hashlib.sha256(GAME).hexdigest(), 'version': '1'}}
        place, keep, first = self.put('mine/setup.exe', fix.inno()), os.path.join(self.base, 'kept'), None
        with mock.patch.object(make_game.beside_module('room'), 'LEAST_FREE', 0):
            for turn in range(2):
                problem, made, _, lines = self.make(place, [recipe], keep=keep)
                self.assertIsNone(problem)
                self.assertEqual(made, [('demo', {'bin/Game.exe': GAME, 'data/a': b'a'})])
                trail = [t for l in lines for t in l.get('peeled', [])]
                self.assertEqual(trail, first or trail)
                self.assertEqual(any('last time' in l.get('step', '') for l in lines), turn == 1)
                first = trail
                self.tools({})      # from now on a tool would fail

    def test_help_is_offered_only_where_a_tool_exists(self):
        for name, data, can in (('setup.exe', fix.inno(), True), ('vise.exe', fix.parts(carried=b'ESIV\x92\x96PE\x01'), False), ('data.z', b'\x13\x5d\x65\x8c' + b'\0' * 60, False)):
            lines = []
            with mock.patch.object(make_game, 'say', side_effect=lambda **what: lines.append(what)):
                make_game.check(self.put(f'only {name}/{name}', data))
            report = next(l['checked'] for l in lines if 'checked' in l)
            self.assertEqual((report['verdict'], bool(report.get('opens')), any('Homeport can try' in a for a in report['advice'])), ('unpack', can, can), name)

    def test_one_without_a_recipe_is_made_once_it_is_loose(self):
        self.tools({'setup.exe': {'tool': 'innoextract', 'files': {'app/Game.exe': GAME}}})
        problem, made, report, _ = self.make(self.put('mine/setup.exe', fix.inno()))
        self.assertIsNone(problem)
        self.assertEqual([(game, sorted(files)) for game, files in made], [(f'win-game-{hashlib.sha256(GAME).hexdigest()[:4]}', ['Game.exe'])])     # neither says more of itself
        self.assertIsNone(report)

    def test_where_it_stops_is_explained(self):
        self.tools({'Step 2 - Setup.rar': {'tool': 'unar', 'password': '1', 'files': {'x': b'x'}}})
        problem, _, report, _ = self.make(self.zip('repack.zip', {'Step 1 - Disable Defender.exe': b'MZ', 'Step 2 - Setup.rar': b'Rar!\x1a\x07\x01\x00'}))
        self.assertEqual(str(problem), 'Step 2 - Setup.rar has a password that Homeport does not know.')
        self.assertEqual((report['verdict'], report['title']), ('unpack', 'This is a repack, not the game'))
        self.assertIn('Do not run', report['advice'][0])
        self.assertIn('has a password', report['advice'][1])
        self.assertIn('repack.zip (a .zip) was opened.', report['advice'][2])
        problem, _, report, _ = self.make(os.path.join(self.base, 'repack.zip'), wanted='demo')
        self.assertIsNone(report)       # added to one game: the reason is shown by itself
        self.assertIn('Password.txt', problem.detail)

    def test_the_peel_command(self):
        self.tools({'setup.exe': {'tool': 'innoextract', 'password': SECRET, 'files': {'app/Game.exe': GAME}}})
        place, note, out = self.put('mine/setup.exe', fix.inno()), self.put('note.txt', SECRET.encode()), os.path.join(self.base, 'loose')

        def run(*more):
            r = subprocess.run([sys.executable, '-B', os.path.join(ROOT, 'app/make_game.py'), 'peel', place, out, *more], env=dict(os.environ), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            self.assertNotIn(SECRET, r.stdout)
            return r.returncode, r.stdout
        self.assertEqual((run()[0], os.path.exists(out)), (1, False))
        code, said = run('--note', note)
        self.assertEqual((code, tree(out)), (0, {'Game.exe': GAME}), said)
        self.assertIn('there already', run('--note', note)[1])
        self.assertEqual([n for n in os.listdir(self.base) if n.startswith('homeport-')], [])

    def test_the_command_hears_how_much_memory_a_tool_may_take(self):
        """The whole way: the variable, another process, and a tool that takes 700 MB."""
        self.tools({'game.7z': {'tool': '7z', 'files': {'Game.exe': GAME}, 'swells': 700, 'for': 1}})
        place, out = self.put('mine/game.7z', b"7z\xbc\xaf'\x1c" + bytes(2000)), os.path.join(self.base, 'loose')

        def run(memory):
            env = dict(os.environ, **({'HOMEPORT_PEEL_MEMORY': memory} if memory else {}))
            r = subprocess.run([sys.executable, '-B', os.path.join(ROOT, 'app/make_game.py'), 'peel', place, out], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            there = os.path.isfile(os.path.join(out, 'Game.exe'))
            shutil.rmtree(out, ignore_errors=True)
            return r.returncode, there, r.stdout
        for memory, name in (('512', '512 MB'), ('-3', '512 MB')):
            code, there, said = run(memory)
            self.assertEqual((code, there), (1, False), said)
            self.assertIn(f'more than {name} of memory', said)
            self.assertIn('Memory for unpacking', said)
        for memory in ('1024', None, 'junk'):
            code, there, said = run(memory)
            self.assertEqual((code, there), (0, True), said)


def real(*names):
    clean = {k: v for k, v in os.environ.items() if not k.startswith('HOMEPORT_')}
    with mock.patch.dict(os.environ, clean, clear=True):
        found = [peel.find_tool(n) for n in names]
    return found if all(found) else None


class RealTools(Case):
    """The stand-ins must speak like these."""
    def use(self, *names):
        paths = real(*names)
        if not paths:
            self.skipTest('not installed: ' + ', '.join(names))
        os.makedirs(os.path.join(self.base, 'tools'))
        for path in paths:
            os.symlink(path, os.path.join(self.base, 'tools', os.path.basename(path)))
        return paths

    def seven(self, name, *options):
        place = self.folder('src', {'Game/Game.exe': GAME, 'Game/data/a.txt': b'a'})
        path = os.path.join(self.base, 'mine', name)
        subprocess.run([real('7z')[0], 'a', '-bso0', '-bsp0', *options, path, os.path.join(place, 'Game')], check=True, stdin=subprocess.DEVNULL)
        return os.path.dirname(path)

    WHOLE = {'Game/Game.exe': GAME, 'Game/data/a.txt': b'a'}

    def test_7z(self):
        self.use('7z')
        self.assertEqual(tree(self.peel(self.seven('g.7z'))), self.WHOLE)
        for name, options in (('body.7z', ['-psecret']), ('names.7z', ['-psecret', '-mhe=on']), ('z.zip', ['-psecret'])):
            shutil.rmtree(os.path.join(self.base, 'mine'))
            place = self.seven(name, *options)
            self.stops('password', place)
            self.put('mine/Password.txt', b'wrong')
            self.assertIn('not the right one', self.stops('password', place), name)
            self.put('mine/Password.txt', b'secret')
            self.assertEqual(tree(self.peel(place)), self.WHOLE, name)

    def test_unar(self):
        if not real('7z'):
            self.skipTest('no 7z to make the archives')
        self.use('unar', 'lsar')
        self.assertEqual(tree(self.peel(self.seven('g.7z'))), self.WHOLE)
        for name, options in (('body.7z', ['-psecret']), ('names.7z', ['-psecret', '-mhe=on'])):
            shutil.rmtree(os.path.join(self.base, 'mine'))
            place = self.seven(name, *options)
            self.stops('password', place)
            self.put('mine/Password.txt', b'wrong')
            self.assertIn('not the right one', self.stops('password', place), name)
            self.put('mine/Password.txt', b'secret')
            self.assertEqual(tree(self.peel(place)), self.WHOLE, name)

    def test_bytes_after_the_end_are_no_failure(self):
        self.use('7z')
        place = self.seven('g.7z')
        with open(os.path.join(place, 'g.7z'), 'ab') as f:
            f.write(b'more' * 100)
        self.assertEqual(tree(self.peel(place)), self.WHOLE)

    def test_a_disc_image(self):
        self.use('7z')
        place = self.folder('src', {'Game.exe': GAME, 'data/a.txt': b'a'})
        os.makedirs(os.path.join(self.base, 'mine'))
        subprocess.run(['/usr/bin/hdiutil', 'makehybrid', '-quiet', '-iso', '-joliet', '-o', os.path.join(self.base, 'mine/g.iso'), place], check=True)
        os.rename(os.path.join(self.base, 'mine/g.iso'), os.path.join(self.base, 'mine/Data_so.bin'))
        # hdiutil writes the names in capitals into one of the image's two lists, and 7-Zip 26.07 and later read that one. Windows takes both.
        loose = {name.lower(): data for name, data in tree(self.peel(os.path.join(self.base, 'mine'))).items()}
        self.assertEqual(loose, {'game.exe': GAME, 'data/a.txt': b'a'})

    def test_every_tool_starts_shut_in(self):
        starts = {'7z': ['i'], 'unar': ['--version'], 'lsar': ['--version'], 'innoextract': ['--version'], 'unshield': ['-V'], 'sfextract': ['--help'], 'go-unarc': ['--help'], 'farc': ['--version']}
        for name, options in starts.items():
            if found := real(name):
                with self.subTest(tool=name):
                    r = subprocess.run(confined.command(confined.Tool(found[0]), options, self.put('mine/a', b''), None, self.base), stdin=subprocess.DEVNULL,
                                       stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, env={'PATH': '/usr/bin:/bin', 'HOME': self.base})
                    self.assertIn(r.returncode, (0, 1, 2), r.stdout)
                    self.assertGreater(len(r.stdout), 5)
                    for bad in ('not permitted', 'Library not loaded', 'Traceback'):
                        self.assertNotIn(bad, r.stdout)

    def test_go_unarc_takes_its_password_from_the_environment(self):
        self.use('go-unarc')
        os.makedirs(self.work)
        peeler = peel.Peeler(self.work)
        self.assertTrue(peeler._hears(peel.find_tool('go-unarc')))
        self.assertFalse(peeler._hears('/bin/cat'))

    def test_broken_files(self):
        self.use('7z', 'unar', 'lsar', 'innoextract')
        for name, data in (('a.7z', b'7z\xbc\xaf\x27\x1c' + b'\0' * 50), ('b.rar', b'Rar!\x1a\x07\x01\x00' + b'\0' * 50), ('c.exe', fix.inno()), ('d.iso', fix.disc())):
            self.stops('damaged', self.put(f'{name}-folder/{name}', data))

    def test_7z_reads_the_same_package_names(self):
        tool = real('7z')
        if not tool:
            self.skipTest('not installed: 7z')
        path = self.put('t.msi', fix.msi({'f1': ('GAME', 'Game.exe')}, {'GAME': ('', 'Game')}))
        said = subprocess.run([tool[0], 'l', '-slt', '-ba', path], stdout=subprocess.PIPE, text=True, stdin=subprocess.DEVNULL).stdout
        with formats.CompoundFile(path) as package:
            self.assertEqual({l[7:]: 1 for l in said.splitlines() if l.startswith('Path = ')}, {n: 1 for n in package.streams})


if __name__ == '__main__':
    unittest.main()
