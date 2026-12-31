#!/usr/bin/env python3
"""What Homeport says about copies of games, from made-up files. Nothing is run."""
import os, shutil, sys, tempfile, unittest, zipfile

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'app'))
import check_game, peel
import peel_fixtures as fix

GOOD = [{'kind': 'processor', 'what': '32-bit x86', 'state': 'works', 'more': ''}, {'kind': 'graphics', 'what': 'DirectDraw', 'state': 'partly', 'more': ''}]
LACKING = dict(kind='runtime', what='msvcp90.dll, vcomp90.dll', state='missing', libraries=['msvcp90.dll', 'vcomp90.dll'],
               more="This game needs Microsoft's msvcp90.dll and vcomp90.dll. Their terms do not allow Homeport to convert them.")


class Checks(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.root, self.work = os.path.join(self.folder.name, 'copy'), os.path.join(self.folder.name, 'work')
        os.makedirs(self.work)

    def tearDown(self):
        self.folder.cleanup()

    def copy(self, **files):
        for name, data in files.pop('files', {}).items():
            path = os.path.join(self.root, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, 'wb') as f:
                f.write(data)
        return self.root

    def examine(self, place, found=GOOD, listed=lambda path: None):
        self.seen = []
        return check_game.examine(place, self.work, lambda path: self.seen.append(path) or found, listed)

    def test_the_game_and_not_its_helpers(self):
        r = self.examine(self.copy(files={'unins000.exe': b'MZ' * 900, 'redist/vcredist_x86.exe': b'MZ' * 900, 'bin/Game.exe': b'MZ' * 500, 'GameLauncher.exe': b'MZ' * 50}))
        self.assertEqual((r['verdict'], [p['name'] for p in r['programs']]), ('maybe', ['Game.exe']))
        self.assertEqual(r['programs'][0]['machine'], '32-bit x86')

    def test_dos_games_and_arcade_machines(self):
        pe = b'MZ' + b'\0' * 58 + (64).to_bytes(4, 'little') + b'PE\0\0' + b'\0' * 200
        dos = b'MZ' + b'\0' * 200
        for files, title, word in (
                ({'DOSBOX/DOSBox.exe': pe, 'DOSBOX/SDL.dll': pe, 'dosbox.conf': b'[autoexec]', 'GAME.EXE': dos}, 'It is a DOS game with DOSBox', 'for the Mac'),
                ({'dosbox-staging.exe': pe, 'data/game.com': b'x'}, 'It is a DOS game with DOSBox', 'for the Mac'),
                ({'scummvm.exe': pe, 'monkey.000': b'x'}, 'It is an old game with ScummVM', 'for the Mac'),
                ({'mame64.exe': pe, 'roms/pacman.zip': b'x'}, 'It is an arcade game with MAME', 'for the Mac'),
                ({'demul.exe': pe, 'roms/naomi.zip': b'x'}, 'It is an arcade game with DEmul', 'emulators'),
                ({'game.exe': pe, 'iDmacDrv32.dll': pe}, 'It was made for an arcade machine', 'Windows PCs'),
                ({'TeknoParrotUi.exe': pe, 'Game/game.exe': pe}, 'It was made for an arcade machine', 'Windows PCs'),
                ({'PLAY.COM': b'\xe9', 'READ.ME': b'x', 'START.BAT': b'play'}, 'It is a DOS program', 'DOSBox')):
            shutil.rmtree(self.root, ignore_errors=True)
            r = self.examine(self.copy(files=files))
            self.assertEqual((r['verdict'], r['title'], r['programs'], self.seen), ('work', title, [], []), files)
            self.assertIn(word, ' '.join(r['advice']))
        # A Windows game may bring DOSBox for an extra, and one may be called after MAME's letters
        for files in ({'Game.exe': pe, 'extras/dosbox/DOSBox.exe': pe, 'extras/OLD.EXE': dos}, {'mamegame.exe': pe}, {'Game.exe': pe, 'setup.com': b'x'}):
            shutil.rmtree(self.root, ignore_errors=True)
            self.assertEqual(self.examine(self.copy(files=files))['verdict'], 'maybe', files)
        shutil.rmtree(self.root)
        old = self.examine(self.copy(files={'Game.exe': dos}), [{'kind': 'processor', 'what': '16-bit Windows program', 'state': 'missing', 'more': ''}])
        self.assertEqual(old['title'], 'It is a 16-bit Windows program')
        self.assertIn('Windows 95', old['advice'][0])

    def test_the_shared_files_of_rpg_maker(self):
        game = {'Dream/RPG_RT.exe': b'MZ' * 900, 'Dream/RPG_RT.ldb': b'x', 'Dream/RPG_RT.lmt': b'x', 'Dream/ChipSet/own.png': b'x'}
        shared = {f'RTP/{folder}/a.png': b'x' for folder in ('Backdrop', 'Battle', 'CharSet', 'ChipSet', 'FaceSet', 'Monster', 'Music', 'Sound', 'System')}
        for ini, more, title, word in (
                (b'[RPG_RT]\r\nGameTitle=a\r\n', {}, 'It may need the shared files of RPG Maker', 'not in this copy'),
                (b'[RPG_RT]\r\nFullPackageFlag=0\r\n', shared, 'It may need the shared files of RPG Maker', '"RTP"'),
                (b'[RPG_RT]\r\nFullPackageFlag=1\r\n', {}, 'It looks possible', '')):
            shutil.rmtree(self.root, ignore_errors=True)
            files = dict(game, **{'Dream/RPG_RT.ini': ini}, **more)
            packed = os.path.join(self.folder.name, 'g.zip')
            with zipfile.ZipFile(packed, 'w') as z:
                for name, data in files.items():
                    z.writestr(name, data)
            for place in (self.copy(files=files), packed):
                r = self.examine(place)
                self.assertEqual((r['verdict'], r['title']), ('maybe', title), place)
                self.assertIn(word, ' '.join(r['advice']))

    def test_installers_that_nothing_opens(self):
        for name, data, words in (('setup.exe', fix.parts(carried=b'ESIV\x92\x96PE\x01'), 'Installer VISE'), ('data.z', b'\x13\x5d\x65\x8c' + b'\0' * 60, 'InstallShield 3')):
            shutil.rmtree(self.root, ignore_errors=True)
            place = self.copy(files={name: data})
            r = self.examine(place)
            self.assertEqual(r['verdict'], 'unpack')
            self.assertIn(words, r['title'])
            self.assertIn('Install', r['advice'][0] + r['steps'][0])
            with self.assertRaises(peel.Stop) as stop:
                peel.Peeler(os.path.join(self.work, name)).peel(place)
            self.assertIn('no tool that opens it', str(stop.exception))

    def test_on_the_list(self):
        place = self.copy(files={'Game.exe': b'MZ'})
        r = self.examine(place, listed=lambda path: ('game', 'Game', True))
        self.assertEqual((r['verdict'], r['game']), ('listed', 'game'))
        r = self.examine(place, GOOD + [LACKING], lambda path: ('game', 'Game', True))
        self.assertEqual((r['verdict'], r['title'], r['game'], r['advice']), ('work', 'Game cannot be made now', 'game', [LACKING['more']]))
        r = self.examine(place, listed=lambda path: ('game', 'Game', False))
        self.assertEqual((r['verdict'], r['game']), ('version', 'game'))

    def test_what_stands_in_the_way(self):
        place = self.copy(files={'Game.exe': b'MZ'})
        add = lambda **f: GOOD + [dict({'more': ''}, **f)]
        self.assertEqual(self.examine(place, add(kind='graphics', what='OpenGL', state='missing'))['verdict'], 'work')
        # only what the game cannot do without counts, once each; the rest is said to be optional
        two = add(kind='input', what='raw input', state='missing') + [dict(kind='network', what='web', state='missing', more='')]
        spare = [dict(kind='graphics', what=what, state='optional', more='') for what in ('OpenGL', 'Vulkan')]
        r = self.examine(place, two + two[-1:] + spare)
        self.assertEqual((r['verdict'], r['title']), ('work', '2 parts are missing'))
        self.assertIn('raw input and web', r['advice'][0])
        self.assertIn('2 more', r['advice'][1])
        self.assertEqual(self.examine(place, GOOD + spare)['verdict'], 'maybe')
        locked = self.examine(place, add(kind='protection', what='SecuROM', state='never') + add(kind='graphics', what='OpenGL', state='missing'))
        self.assertEqual(locked['verdict'], 'never')
        self.assertIn('SecuROM', locked['advice'][0])
        # a locked program beside a larger one that would not do either is the game; beside one that would, it says nothing
        two = os.path.join(self.copy(files={'two/Tool.exe': b'MZ' * 9, 'two/Game.exe': b'MZ'}), 'two')
        lock = [dict(kind='protection', what='StarForce', state='never', more='')]
        by_name = lambda main: lambda path: main if path.endswith('Tool.exe') else GOOD + lock
        for main, verdict in ((add(kind='network', what='web', state='missing'), 'never'), (GOOD, 'maybe')):
            self.assertEqual(check_game.examine(two, self.work, by_name(main), lambda path: None)['verdict'], verdict)
        arm = self.examine(place, [{'kind': 'processor', 'what': '64-bit ARM', 'state': 'missing', 'more': ''}])
        self.assertEqual((arm['verdict'], arm['title']), ('work', 'It is a 64-bit ARM program'))
        self.assertIn('Windows on ARM', arm['advice'][0])
        dos = self.examine(place, [{'kind': 'processor', 'what': '32-bit DOS program', 'state': 'missing', 'more': ''}])
        self.assertIn('DOSBox', dos['advice'][0])

    def test_what_is_refused_before_anything_is_built(self):
        """Making an app asks first. Only what may be used for less than the whole game can be tried all the same."""
        add = lambda kind, what, state='missing', more='': GOOD[kind == 'processor':] + [dict(kind=kind, what=what, state=state, more=more)]
        for found, word in ((add('processor', '.NET'), '.NET'), (add('processor', '64-bit ARM'), 'ARM'), (add('code', 'Mono'), 'Mono'), (add('protection', 'code that is packed or encrypted'), 'unpacks itself'),
                            (add('protection', 'UPX', more='it was packed by a kind of UPX that Homeport does not know'), 'a kind of UPX'), (add('protection', 'SecuROM', 'never'), 'SecuROM')):
            what, more, may_try = check_game.refusal(found)
            self.assertTrue(what.endswith('.') and word in what + more and not may_try, (what, more))
        what, more, may_try = check_game.refusal(add('graphics', 'Vulkan') + add('graphics', 'Vulkan'))
        self.assertEqual((what, may_try), ('Homeport cannot do Vulkan yet, and the game needs it to run.', True))
        self.assertIn('try it all the same', more)
        for found in (GOOD, add('graphics', 'Vulkan', 'optional'), add('graphics', 'GDI+'), add('processor', '64-bit x86', 'partly'), add('network', 'web'), add('processor', 'unread')):
            self.assertIsNone(check_game.refusal(found))
        self.assertEqual(check_game.refusal(add('graphics', 'Vulkan') + [LACKING]),
                         ("This game needs Microsoft's msvcp90.dll and vcomp90.dll.", 'Their terms do not allow Homeport to convert them.', False))

    def test_a_64_bit_game(self):
        place = self.copy(files={'Game.exe': b'MZ'})
        wide = [{'kind': 'processor', 'what': '64-bit x86', 'state': 'partly', 'more': ''}]
        calls = [{'kind': 'calls', 'what': '63 of its 345 Windows calls', 'state': 'partly', 'more': ''}]
        r = self.examine(place, wide)
        self.assertEqual((r['verdict'], r['advice'][0]), ('maybe', 'Nothing it asks for is known to be missing.'))
        r = self.examine(place, wide + calls)       # possible, and honest about what may stop it
        self.assertEqual((r['verdict'], r['programs'][0]['machine']), ('maybe', '64-bit x86'))
        self.assertIn('63 of its 345 Windows calls are not there yet', r['advice'][0])
        lacks = [{'kind': 'graphics', 'what': 'Direct3D 8', 'state': 'missing', 'more': ''}]
        r = self.examine(place, wide + calls + lacks)
        self.assertEqual((r['verdict'], r['title']), ('work', '1 part is missing'))
        self.assertIn('32-bit version', ' '.join(r['advice']))
        self.assertNotIn('32-bit version', ' '.join(self.examine(place, GOOD + lacks)['advice']))

    def test_packages(self):
        for data, word in ((b'Rar!\x1a\x07\x01\0', 'RAR'), (b'7z\xbc\xaf\x27\x1c', '7-Zip'), (b'ArC\x01', 'FreeArc'), (b'\0' * 0x8001 + b'CD001', 'disc')):
            place = os.path.join(self.folder.name, 'thing.bin')
            with open(place, 'wb') as f:
                f.write(data)
            r = self.examine(place)
            self.assertEqual(r['verdict'], 'unpack')
            self.assertIn(word, r['title'])
        r = self.examine(self.copy(files={'setup_game_1.0.exe': b'MZ' + b'\0' * 100 + b'Inno Setup Setup Data'}))
        self.assertEqual((r['verdict'], r['programs'], self.seen), ('unpack', [], []))
        self.assertIn('Inno Setup', r['title'])

    def test_fitgirl_freearc_is_told_apart(self):
        body = b'ArC\x01\x08lzma:mfbt4:d1m\x00\x6c\x82'
        stored = peel.formats._crc32_reflected(body, peel.formats.FREARC_CRC_POLYS['fitgirl']).to_bytes(4, 'little')
        place = os.path.join(self.folder.name, 'fg-01.bin')
        with open(place, 'wb') as f:
            f.write(b'ArC\x01' + b'\0' * 4000 + body + stored)
        r = self.examine(place)
        self.assertEqual(r['verdict'], 'unpack')
        self.assertIn("FitGirl's checksum", r['title'])
        self.assertIn('farc', r['tools'])
        self.assertIn('farc', ' '.join(r['steps']))

    def test_repack(self):
        r = self.examine(self.copy(files={'Step 1 - Disable Defender.exe': b'MZ', 'Step 2 - Setup.rar': b'Rar!\x1a\x07', 'Password.txt': b'x'}))
        self.assertEqual((r['verdict'], r['title']), ('unpack', 'This is a repack, not the game'))
        self.assertIn('Do not run', r['advice'][0])

    def test_a_loose_game_with_scripts_is_a_game(self):
        game = fix.parts()
        for extra in ({'tf_window.bat': b'game.exe -window'}, {'Scripts/table.vbs': b'x = 1', 'Scripts.txt': b'use CreateObject("Table") here'},
                      {'SFX/Step/Step1.ogg': b'OggS', 'Step2.ogg': b'OggS'}, {'avformat64.dll': fix.program(dll=True, more=b'Nullsoft Streaming Video NullsoftInst')}):
            with self.subTest(extra=list(extra)):
                shutil.rmtree(self.root, ignore_errors=True)
                r = self.examine(self.copy(files={'Game.exe': game, **extra}))
                self.assertEqual((r['verdict'], [p['name'] for p in r['programs']], r['layers']), ('maybe', ['Game.exe'], []))

    def test_a_script_still_marks_a_repack(self):
        off = 'powershell Set-MpPreference -DisableRealtimeMonitoring $true'
        for name, files in (('no game', {'install.bat': b'start x'}), ('switches off Defender', {'Game.exe': fix.parts(), 'run first.bat': off.encode()}),
                            ('the same in wide letters', {'Game.exe': fix.parts(), 'run first.bat': off.encode('utf-16')}),
                            ('a tool, and the game in archives', {'QuickSFV.exe': fix.parts(), 'verify.bat': b'start QuickSFV', 'fg-01.bin': fix.freearc() + b'\0' * 9000})):
            with self.subTest(name=name):
                shutil.rmtree(self.root, ignore_errors=True)
                r = self.examine(self.copy(files=files))
                self.assertEqual((r['verdict'], r['title'], r['programs']), ('unpack', 'This is a repack, not the game', []))

    def test_what_a_program_looks_for_is_not_what_it_carries(self):
        seven, rar = b'7z\xbc\xaf\x27\x1c', b'Rar!\x1a\x07\x01'
        for data, key in ((fix.parts(text=seven + rar), None), (fix.parts(carried=seven), '7zsfx'), (fix.parts(resources=rar), 'rarsfx'), (fix.parts(text=b'Nullsoft Streaming Video'), None),
                          (fix.parts(carried=b'\xef\xbe\xad\xdeNullsoftInst'), 'nsis'), (fix.parts(carried=b'wwgT)H5\x14'), 'clickteam'), (fix.parts(carried=b'ESIV\x92\x96PE\x01'), 'vise'), (fix.parts(text=b'ESIV', carried=b'level'), None), (fix.parts(text=b'wwgT)H5\x14'), None),
                          (fix.parts(resources=b'Inno Setup rDlPtS\xcd\xe6\xd7{\x0b*\x01\0\0\0'), 'inno'), (fix.parts(resources=b'Inno Setup rDlPtS\xcd\xe6\xd7{\x0b*\x02\0\0\0'), 'innonew')):
            self.assertEqual(check_game.magic_of(data), key)
        r = self.examine(self.one('Game 6.0.exe', fix.parts(carried=b'wwgT)H5\x14')))
        self.assertEqual((r['verdict'], r['tools'], self.seen), ('unpack', [], []))
        self.assertIn('a Clickteam installer', r['title'])
        self.assertNotIn('Do not run', str(r))      # the advice is to install it, on a PC
        r = self.examine(self.one('Game 6.0.exe', fix.parts(resources=b'Inno Setup rDlPtS\xcd\xe6\xd7{\x0b*\x02\0\0\0')))
        self.assertEqual((r['verdict'], self.seen), ('unpack', []))
        self.assertIn('of a new kind', r['title'])
        self.assertIn('after 1.9', str(r))

    def test_lha(self):
        r = self.examine(self.one('game.lzh', fix.lha()))
        self.assertEqual((r['verdict'], r['title'], r['tools']), ('unpack', 'This is an LHA archive', ['unar/lsar']))
        self.assertIn('LHA', self.examine(self.one('game.bin', fix.lha()))['title'])

    def test_the_program_that_does_the_work_comes_first(self):
        names = lambda files: [n for n, _ in check_game.in_order(files.items())]
        unreal = {'Game.exe': 200, 'Engine/Binaries/Win64/Tool.exe': 900, 'Engine/Extras/Redist/en-us/UEPrereqSetup_x64.exe': 5000, 'Proj/Binaries/Win64/Proj-Win64-Shipping.exe': 90000}
        self.assertEqual(names(unreal)[:2], ['Proj/Binaries/Win64/Proj-Win64-Shipping.exe', 'Game.exe'])
        self.assertEqual(names(unreal)[-1], 'Engine/Extras/Redist/en-us/UEPrereqSetup_x64.exe')
        self.assertEqual(names({'UnityCrashHandler64.exe': 900, 'Game.exe': 100})[0], 'Game.exe')
        self.assertEqual(names({'crashpad_handler.exe': 900, 'lua.exe': 800, 'Game.exe': 100})[0], 'Game.exe')
        self.assertEqual(names({'Game_ng.exe': 100, 'Modules/Server/Game.exe': 2000})[0], 'Modules/Server/Game.exe')
        self.assertEqual(names({'Game.exe': 1000, 'Modules/Server/Game.exe': 900})[0], 'Game.exe')
        self.assertEqual(names({'Game.exe': 100, 'Tools/Map.exe': 2000})[0], 'Game.exe')

    def test_a_program_that_only_starts_another(self):
        place = self.copy(files={'Start.exe': b'MZ', 'data/RT.exe': b'MZ' * 50})
        starter = GOOD[:1] + [dict(kind='mechanism', what='starts other programs', state='partly', more='')]
        calls = dict(kind='calls', what='9 of its 90 Windows calls', state='partly', more='')
        look = lambda first: check_game.examine(place, self.work, lambda path: first if path.endswith('Start.exe') else GOOD + [calls], lambda path: None)
        r = look(starter)
        self.assertEqual([p['name'] for p in r['programs']], ['RT.exe', 'Start.exe'])
        self.assertIn('9 of its 90', r['advice'][0])
        self.assertEqual(look(starter + GOOD[1:])['programs'][0]['name'], 'Start.exe')      # it draws: it is the game

    def test_nothing_is_said_to_be_missing_only_when_nothing_is(self):
        place = self.copy(files={'Game.exe': b'MZ'})
        calls = [dict(kind='calls', what='74 of its 358 Windows calls', state='partly', more='')]
        spare = [dict(kind='graphics', what='OpenGL', state='optional', more='')]
        for found, there in ((GOOD, 'Nothing it asks for'), (GOOD + calls, '74 of its 358 Windows calls are not there yet'), (GOOD + spare, 'Not there yet: OpenGL. The game may do without it.')):
            r = self.examine(place, found)
            self.assertEqual(r['verdict'], 'maybe')
            self.assertIn(there, r['advice'][0])
            self.assertEqual('Nothing' in str(r['advice']), found is GOOD)

    def test_a_library_that_the_copy_lacks_is_not_homeports_gap(self):
        lost = lambda what: dict(kind='library', what=what, state='missing', more='', lost='game')
        place = self.copy(files={'Game.exe': b'MZ', 'other/own.dll': b'MZ'})
        r = self.examine(place, GOOD + [lost('gone.dll')])
        self.assertEqual((r['verdict'], r['title']), ('work', 'A part of the game is not there'))
        self.assertNotIn('Homeport cannot', str(r['advice']))
        r = self.examine(place, GOOD + [lost('own.dll')])     # it is in the copy, in another folder
        self.assertEqual(r['verdict'], 'maybe')
        self.assertIn('other/own.dll', str(r['programs'][0]['found']))

    def test_a_zip_is_looked_into_without_unpacking_it(self):
        place = os.path.join(self.folder.name, 'game.zip')
        with zipfile.ZipFile(place, 'w') as z:
            z.writestr('Game/Game.exe', b'MZ game')
            z.writestr('Game/data.pck', b'x' * 1000)
            z.writestr('../outside.exe', b'MZ out')
        r = self.examine(place)
        self.assertEqual(r['verdict'], 'maybe')
        self.assertEqual(os.path.getsize(os.path.join(self.work, 'look/Game/data.pck')), 0)
        self.assertFalse(os.path.exists(os.path.join(self.work, 'outside.exe')))

    def test_nothing(self):
        self.assertEqual(self.examine(self.copy(files={'notes.txt': b'hello'}))['verdict'], 'nothing')
        os.makedirs(os.path.join(self.root, 'empty'))
        self.assertEqual(self.examine(os.path.join(self.root, 'empty'))['verdict'], 'nothing')

    def one(self, name, data):
        place = os.path.join(self.folder.name, name)
        with open(place, 'wb') as f:
            f.write(data)
        return place

    def zip(self, name, files, compression=zipfile.ZIP_STORED):
        place = os.path.join(self.folder.name, name)
        with zipfile.ZipFile(place, 'w', compression=compression) as z:
            for inside, data in files.items():
                z.writestr(inside, data)
        return place

    def formats(self, report):
        return ' | '.join(layer['format'] for layer in report['layers'])

    def test_repack_chain_layers_tools_and_password(self):
        place = self.zip('repack.zip', {
            'Step 1 - Disable Defender.exe': b'MZ' + b'\0' * 120,
            'Step 2 - Game.rar': b'Rar!\x1a\x07\x01\x00' + b'\0' * 80,
            'Step 3 - data.bin': b'ArC\x01' + b'\0' * 80,
            'Password.txt': b'Password: secret\r\n',
            'readme.txt': b'Sample repack\r\n',
        })
        r = self.examine(place)
        self.assertEqual((r['verdict'], r['title']), ('unpack', 'This is a repack, not the game'))
        self.assertIn('Do not run', r['advice'][0])
        self.assertEqual(r['programs'], [])
        self.assertEqual(self.seen, [])  # nothing in a repack is surveyed or run
        formats = self.formats(r)
        self.assertIn('store-only outer ZIP wrapper', formats)
        self.assertNotIn('Defender', formats)  # only what leads to the game is a layer
        self.assertIn('RAR5 archive', formats)
        self.assertIn('FreeArc archive', formats)
        names = [layer['name'] for layer in r['layers']]
        self.assertNotIn('Step 1 - Disable Defender.exe', names)
        self.assertIn('Step 2 - Game.rar', names)
        self.assertIn('unar/lsar', r['tools'])
        self.assertIn('go-unarc', r['tools'])
        steps = '\n'.join(r['steps'])
        self.assertIn('lsar', steps)
        self.assertIn('unar', steps)
        self.assertIn('go-unarc', steps)
        self.assertIn('Do not run', steps)
        self.assertIn('Step 1 - Disable Defender.exe', r['steps'][-2])  # named once, to leave alone
        self.assertIn('Password.txt', steps)
        self.assertNotIn('ocean', steps + '\n'.join(r['advice']))  # the report may be shared
        self.assertIn('unar/lsar', '\n'.join(r['advice']))

    def test_a_repack_of_many_files_has_few_steps(self):
        files = {f'fg-0{n}.bin': b'ArC\x01' + b'\0' * 80 for n in range(9)}
        files.update({'Redist/vcredist_x86.exe': b'MZ' + b'\0' * 100 + b'7-Zip SFX', 'winrar-x64-701.exe': b'MZ' + b'\0' * 100 + b'7-Zip SFX',
                      'Step 0 - Tools.rar': b'Rar!\x1a\x07\x01\x00' + b'\0' * 80, 'Step 2 - Game.rar': b'Rar!\x1a\x07\x01\x00' + b'\0' * 80,
                      'Step 1 - Disable Defender.rar': b'Rar!\x1a\x07\x01\x00' + b'\0' * 80, 'setup.exe': b'MZ' + b'\0' * 100 + b'Inno Setup'})
        r = self.examine(self.copy(files=files))
        self.assertLessEqual(len(r['steps']), 5)
        self.assertIn('Step 2 - Game.rar', '\n'.join(r['steps']))
        self.assertIn('8 more like it', '\n'.join(r['steps']))
        for name in ('Step 0 - Tools.rar', 'Step 1 - Disable Defender.rar', 'winrar-x64-701.exe'):
            self.assertEqual([name in step for step in r['steps']].count(True), 1)
            self.assertIn('Do not run or open', next(step for step in r['steps'] if name in step))

    def test_microsofts_libraries_are_named(self):
        place = self.copy(files={'Game.exe': b'MZ', 'redist/vcredist_x86.exe': b'MZ'})     # a package beside it changes nothing
        r = self.examine(place, GOOD + [LACKING])
        self.assertEqual((r['verdict'], r['title'], r['advice']), ('work', 'It needs msvcp90.dll and vcomp90.dll', [LACKING['more']]))
        r = self.examine(place, GOOD + [LACKING, dict(kind='graphics', what='OpenGL', state='missing', more='')])
        self.assertEqual(r['title'], '1 part is missing')
        self.assertIn('cannot do OpenGL yet', r['advice'][0])
        self.assertIn(LACKING['more'], r['advice'])
        both = [dict(LACKING, what='d3dx11_43.dll'), dict(kind='graphics', what='D3DX11', state='missing', more='')]     # one thing, told once
        self.assertEqual(self.examine(place, GOOD + both)['title'], 'It needs d3dx11_43.dll')

    def test_a_program_that_is_there_twice(self):
        r = self.examine(self.copy(files={'Game.exe': b'MZ', 'Game_debug.exe': b'MZ' * 900}))
        self.assertEqual([p['name'] for p in r['programs']], ['Game.exe'])

    def test_store_only_zip_wrapper_is_reported_only_around_packages(self):
        stored = self.zip('stored.zip', {'data.rar': b'Rar!\x1a\x07\x01\x00' + b'\0' * 40})
        r = self.examine(stored)
        self.assertEqual(r['verdict'], 'unpack')
        self.assertIn('store-only outer ZIP wrapper', self.formats(r))
        self.assertIn('RAR5 archive', self.formats(r))
        self.assertEqual(r['tools'], ['unar/lsar'])
        self.assertEqual(r['advice'][0], check_game.OPEN['archive'])
        deflated = self.zip('deflated.zip', {'data.rar': b'Rar!\x1a\x07\x01\x00' + b'\0' * 4000}, zipfile.ZIP_DEFLATED)
        r = self.examine(deflated)
        self.assertIn('RAR5 archive', self.formats(r))
        self.assertNotIn('store-only', self.formats(r))

    def test_mixed_bins_are_classified_by_magic(self):
        place = self.copy(files={
            'first.bin': b'\0' * 0x8001 + b'CD001' + b'\0' * 100,
            'second.bin': b'MZ' + b'\0' * 100 + b'JR.Inno.Setup' + b'\0' * 20,
            'third.bin': b'ArC\x01' + b'\0' * 100,
            'fourth.bin': b'\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1' + b'\0' * 100,
        })
        r = self.examine(place)
        self.assertEqual((r['verdict'], r['programs'], self.seen), ('unpack', [], []))
        formats = self.formats(r)
        self.assertIn('disc image', formats)
        self.assertIn('Inno Setup', formats)
        self.assertIn('FreeArc', formats)
        self.assertIn('Windows Installer', formats)
        for tool in ('7z', 'innoextract', 'go-unarc', 'msiextract'):
            self.assertIn(tool, r['tools'])
        self.assertIn('first.bin', r['title'])
        self.assertEqual(r['advice'][0], check_game.OPEN['disc'])
        self.assertEqual(len(r['layers']), 4)

    def test_rar5_7z_sfx_advinst_setup_factory_and_inno_headers(self):
        cases = [
            ('thing.rar', b'Rar!\x1a\x07\x01\x00' + b'\0' * 60, 'a RAR5 archive', ['unar/lsar'], check_game.OPEN['archive']),
            ('sfx.exe', b'MZ' + b'\0' * 200 + b'7-Zip SFX' + b'\0' * 20, '7-Zip self-extracting archive', ['7z'], check_game.OPEN['installer']),
            ('sfx2.exe', b'MZ' + b'\0' * 200 + b'7z\xbc\xaf\x27\x1c' + b'\0' * 20, '7-Zip self-extracting archive', ['7z'], check_game.OPEN['installer']),
            ('boot.exe', b'MZ' + b'\0' * 100 + b'ADVINSTSFX' + b'\0' * 40, 'Advanced Installer package (ADVINSTSFX)', ['7z', 'msiextract'], check_game.OPEN['installer']),
            ('setup.exe', b'MZ' + b'\0' * 100 + b'Setup Factory' + b'\0' * 20, 'Setup Factory installer', ['sfextract'], check_game.OPEN['installer']),
            ('inno.exe', b'MZ' + b'\0' * 100 + b'JR.Inno.Setup' + b'\0' * 20, 'Inno Setup installer', ['innoextract'], check_game.OPEN['installer']),
        ]
        for name, data, word, tools, advice in cases:
            with self.subTest(name=name):
                r = self.examine(self.one(name, data))
                self.assertEqual(r['verdict'], 'unpack')
                self.assertIn(word, self.formats(r))
                self.assertEqual(r['tools'], tools)
                self.assertEqual(r['advice'][0], advice)
                self.assertTrue(r['steps'])
                self.assertIn(word.split()[0], r['title'])
                self.assertEqual(self.seen, [])
        advinst = self.examine(self.one('boot2.exe', b'MZ' + b'\0' * 100 + b'ADVINSTSFX'))
        self.assertIn('msiextract', '\n'.join(advinst['steps']))

    def test_msi_and_script_renames_are_refused(self):
        msi = self.examine(self.one('data.bin', b'\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1' + b'\0' * 80))
        self.assertEqual(msi['verdict'], 'unpack')
        self.assertIn('Windows Installer', self.formats(msi))
        self.assertEqual(msi['tools'], ['msiextract'])
        self.assertIn('msiextract', '\n'.join(msi['steps']))
        script = self.examine(self.copy(files={'payload.dat': b'CreateObject("WScript.Shell")\r\n'}))
        self.assertEqual((script['verdict'], script['title'], script['programs'], self.seen),
                         ('unpack', 'This is a repack, not the game', [], []))
        self.assertIn('Do not run', '\n'.join(script['steps']))
        self.assertIn('script', self.formats(script))
        single = self.examine(self.one('run.vbs', b'WScript.Echo "hi"\r\n'))
        self.assertEqual(single['verdict'], 'unpack')
        self.assertIn('script', self.formats(single))

    def test_thumbnails_and_documents_are_not_installers(self):
        for far in (0, 200):  # where the list of the file's parts stands, in sectors
            for name, streams, installer in (('Thumbs.db', {'256_1': b'jpeg' * 90, 'Catalog': b'x'}, False), ('Readme.doc', {'WordDocument': b'x'}, False),
                                             ('setup.msi', {'!_StringPool': b'x', '!File': b'x'}, True)):
                data = bytearray(fix.compound(streams, packed=installer))
                at = check_game.directory_of(data)
                if far:
                    data += b'\0' * (far * 512) + data[at:at + 512]
                    data[48:52] = (len(data) // 512 - 2).to_bytes(4, 'little')
                path = os.path.join(self.work, name)
                with open(path, 'wb') as f:
                    f.write(data)
                self.assertEqual(check_game.magic_of(*check_game.probe_file(path)), 'msi' if installer else None, (name, far))
                self.assertEqual(peel.kind_of(name, bytes(data[:64]), lambda: check_game.probe_file(path)), 'msi' if installer else None)
                packed = os.path.join(self.work, f'{far}{name}.zip')
                with zipfile.ZipFile(packed, 'w', zipfile.ZIP_DEFLATED) as z:
                    z.writestr(name, bytes(data))
                with zipfile.ZipFile(packed) as z:
                    self.assertEqual(check_game.magic_of(*check_game.zip_probe(z, z.infolist()[0])), 'msi' if installer else None, (name, far))

    def test_a_folder_with_nothing_but_thumbnails(self):
        r = self.examine(self.copy(files={'Thumbs.db': fix.compound({'256_1': b'jpeg' * 90}, packed=False), 'art/a.bmp': b'BM'}))
        self.assertNotIn('Installer', str(r))

    def test_decoy_and_setup_binaries_are_never_the_game(self):
        r = self.examine(self.copy(files={'Defender Control.exe': b'MZ', 'Windows Defender.exe': b'MZ'}))
        self.assertEqual((r['verdict'], r['programs'], self.seen), ('unpack', [], []))
        self.assertIn('Do not run', r['advice'][0])
        self.assertIn('Defender', self.formats(r))
        setup = self.examine(self.one('setup.exe', b'MZ'))
        self.assertEqual((setup['verdict'], setup['programs'], self.seen), ('unpack', [], []))
        self.assertIn('setup.exe', setup['title'])
        self.assertIn('Do not run', '\n'.join(setup['steps']))


if __name__ == '__main__':
    unittest.main()
