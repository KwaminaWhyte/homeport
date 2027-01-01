#!/usr/bin/env python3
"""DLLs that no import list tells of: those whose names stand in the program, and those that turn up when Homeport tries the app."""
import hashlib, os, random, struct, sys, tempfile, unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', '..', 'convert'), os.path.join(HERE, '..', '..', 'convert', 'translate'), os.path.join(HERE, '..', '..', 'app')]
import found_modules, named
from test_converter import convert_main, write_fixture
from test_runtimes import record


def hide_code(path):
    """Adds a third part to a DLL, which may run and looks like noise."""
    with open(path, 'rb') as f:
        data = bytearray(f.read())
    at, noise = struct.unpack_from('<I', data, 0x3c)[0], random.Random(1).randbytes(0x8000)
    table = at + 24 + struct.unpack_from('<H', data, at + 20)[0]
    place = struct.unpack_from('<I', data, at + 24 + 56)[0]
    data[table + 80:table + 120] = struct.pack('<8sIIIIIIHHI', b'.reloc', len(noise), place, len(noise), len(data), 0, 0, 0, 0, 0xe2000060)
    struct.pack_into('<H', data, at + 6, 3)
    struct.pack_into('<I', data, at + 24 + 56, place + len(noise))
    with open(path, 'wb') as f:
        f.write(data + noise)


class ByName(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name

    def program(self, *texts):
        exe = write_fixture(self.folder, 'game.exe', dll=False, imagebase=0x400000)
        with open(exe, 'ab') as f:  # behind the sections, as an installer's text would be; only the name counts
            f.write(b'\0' + b'\0'.join(texts) + b'\0')
        return exe

    def converted(self, exe, *options):
        out = os.path.join(self.folder, 'code')
        convert_main(exe, out, '--look', self.folder, *options)
        with open(os.path.join(out, 'program.c')) as f:
            return f.read()

    def test_names_stand_whole(self):
        data = b'\0maps\\one.dll\0%stwo.dll\0three.dllx\0"FOUR.DLL"\0.dll\0\0' + 'vier.dll'.encode('utf-16le') + b'\0\0'
        self.assertEqual(sorted(named.whole_names(data)), ['four.dll', 'one.dll', 'vier.dll'])

    def test_names_put_together(self):
        """The names in Enemy Territory, and what must not fit."""
        there = ['cgame_mp_x86.dll', 'ui_mp_x86.dll', 'pbag.dll', 'vid_3.dll', 'vid_x.dll', 'physics.dll']
        self.assertEqual(named.named_among(b'\0%s_mp_x86.dll\0', there), ['cgame_mp_x86.dll', 'ui_mp_x86.dll'])
        self.assertEqual(named.named_among('\0mods\\%s\\%s_mp_x86.dll\0'.encode('utf-16le') + b'\0', there), ['cgame_mp_x86.dll', 'ui_mp_x86.dll'])
        self.assertEqual(named.named_among(b'\0_mp_x86.dll\0', there), ['cgame_mp_x86.dll', 'ui_mp_x86.dll'])
        self.assertEqual(named.named_among(b'\0vid_%d.dll\0', there), ['vid_3.dll'])
        for nothing in (b'\0%s.dll\0', b"\0calling LoadLibrary( '%s.dll' ):\0", b'\0.dll\0', b'\0sics.dll\0', b'\0_x86.dllx\0', b'\0g_%s.dll\0'):
            self.assertEqual(named.named_among(nothing, there), [], nothing)

    def test_a_dll_whose_name_is_put_together(self):
        write_fixture(self.folder, 'mod/game_mp_x86.dll')
        self.assertIn('"game_mp_x86.dll", 0x', self.converted(self.program(b'%s_mp_x86.dll')))

    def test_a_dll_in_a_folder(self):
        write_fixture(self.folder, 'parts/One.dll')
        write_fixture(self.folder, 'parts/never_named.dll', imagebase=0x20000000)
        write_fixture(self.folder, 'parts/dsound.dll', imagebase=0x30000000)     # the kit's own is taken
        code = self.converted(self.program(b'parts\\one.dll', b'dsound.dll'))
        self.assertIn('"One.dll"', code)
        self.assertNotIn('never_named', code)
        self.assertNotIn('"dsound.dll"', code)

    def test_a_protection_is_left_out(self):
        """A part that may run and holds no code, though the DLL does not begin in it. When the program imports the DLL it is tried all the same."""
        hide_code(write_fixture(self.folder, 'parts/guard.dll'))
        code = self.converted(self.program(b'guard.dll'))
        self.assertIn('{"GUARD", 126u}', code)
        self.assertNotIn('"guard.dll", 0x', code)
        exe = write_fixture(self.folder, 'game.exe', dll=False, imagebase=0x400000, imports=[('guard.dll', ['doit'])])
        hide_code(write_fixture(self.folder, 'guard.dll', exports=[('doit', None, 0x1000)]))
        self.assertIn('"guard.dll", 0x', self.converted(exe))

    def test_without_one(self):
        write_fixture(self.folder, 'parts/one.dll')
        code = self.converted(self.program(b'one.dll'), '--without', 'One.dll')
        self.assertIn('{"ONE", 126u}', code)
        self.assertNotIn('"one.dll", 0x', code)

    def test_the_file_is_known_by_its_contents(self):
        path = write_fixture(self.folder, 'parts/one.dll')
        with open(path, 'rb') as f:
            sha = hashlib.sha256(f.read()).hexdigest()
        self.assertIn('{0u, "%s"},' % sha, self.converted(self.program(), '--module', path))

    def test_without_the_folder_nothing_is_guessed(self):
        write_fixture(self.folder, 'parts/one.dll')
        out = os.path.join(self.folder, 'code')
        convert_main(self.program(b'one.dll'), out)
        with open(os.path.join(out, 'program.c')) as f:
            self.assertNotIn('one.dll', f.read())


class PlugIns(unittest.TestCase):
    """DLLs that import from the program itself, as Orbiter's planets do. Nothing in it names them."""
    def test_they_come_along(self):
        with tempfile.TemporaryDirectory() as folder:
            exe = write_fixture(folder, 'Game.exe', dll=False, imagebase=0x400000, exports=[('version', None, 0x1000)])
            write_fixture(folder, 'worlds/moon.dll', imports=[('GAME.exe', ['version'])])
            write_fixture(folder, 'worlds/other.dll')
            with open(os.path.join(folder, 'worlds/broken.dll'), 'wb') as f:
                f.write(b'game.exe, but no DLL')
            self.assertEqual(named.plug_ins(exe, {n: [os.path.join(folder, 'worlds', n)] for n in ('moon.dll', 'other.dll', 'broken.dll')}), ['moon.dll'])
            self.assertEqual(named.plug_ins(os.path.join(folder, 'setup.exe'), {'moon.dll': [os.path.join(folder, 'worlds/moon.dll')]}), [])
            out = os.path.join(folder, 'code')
            convert_main(exe, out, '--look', folder)
            with open(os.path.join(out, 'program.c')) as f:
                code = f.read()
            self.assertIn('"moon.dll", 0x', code)
            self.assertNotIn('other.dll', code)


    def test_a_dll_that_answers_to_the_names_in_the_program(self):
        """The program looks through a folder and asks each DLL there for functions by name. The player picks one of them later."""
        with tempfile.TemporaryDirectory() as folder:
            exe = write_fixture(folder, 'Game.exe', dll=False, imagebase=0x400000)
            with open(exe, 'ab') as f:
                f.write(b'\0plugins\\*.dll\0GetPluginInfo\0PluginStart\0DllRegisterServer\0Open\0')
            write_fixture(folder, 'plugins/filter.dll', exports=[('GetPluginInfo', None, 0x1000), ('PluginStart', None, 0x1004), ('DllMain', None, 0x1008)])
            write_fixture(folder, 'plugins/com.dll', exports=[('DllRegisterServer', None, 0x1000)], imagebase=0x20000000)
            write_fixture(folder, 'plugins/short.dll', exports=[('Open', None, 0x1000)], imagebase=0x30000000)
            write_fixture(folder, 'plugins/much.dll', exports=[('GetPluginInfo', None, 0x1000), ('one', None, 0x1000), ('two', None, 0x1000)], imagebase=0x38000000)
            out = os.path.join(folder, 'code')
            convert_main(exe, out, '--look', folder)
            with open(os.path.join(out, 'program.c')) as f:
                code = f.read()
            self.assertIn('"filter.dll", 0x', code)
            for name in ('com.dll', 'short.dll'):
                self.assertNotIn(f'"{name}", 0x', code)
            self.assertIn('"much.dll", 0x', code)       # two have the function that is asked for

    def test_what_plug_ins_have_in_common(self):
        """As Ogre's: one function that is asked for, among hundreds that C++ exports."""
        much, data = [b'?one@@', b'?two@@', b'?three@@', b'?four@@', b'?five@@'], b'\0dllStartPlugin\0?one@@\0?something@@\0'
        self.assertEqual(named.answering(data, {'a.dll': [b'dllStartPlugin', *much], 'b.dll': [b'dllStartPlugin', *much], 'c.dll': much}), ['a.dll', 'b.dll'])
        self.assertEqual(named.answering(data, {'a.dll': [b'dllStartPlugin', *much], 'c.dll': much}), [])
        self.assertEqual(named.answering(b'\0nothing\0', {'a.dll': [b'dllStartPlugin'], 'b.dll': [b'dllStartPlugin']}), [])


class InTheTrial(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.work, self.known, self.tried, self.failing = folder.name, set(), 0, False
        self.kept = os.path.join(self.work, 'home/Library/Application Support/game/not converted')

    def trial(self, needs, name='/tmp/part.dll'):
        """A game that loads these one after another, and writes down the first that it cannot load, as the kit does."""
        def run():
            self.tried += 1
            self.assertFalse(os.path.exists(self.kept))
            for data in needs() if callable(needs) else needs:
                sha = hashlib.sha256(data).hexdigest()
                if sha not in self.known:
                    os.makedirs(self.kept, exist_ok=True)
                    with open(os.path.join(self.kept, sha + '.dll'), 'wb') as f:
                        f.write(data)
                    with open(os.path.join(self.kept, 'list.txt'), 'a') as f:
                        f.write(f'{sha} {name}\n')
                    if self.failing:
                        raise ValueError('it stopped')
                    return 'poor'
            return 'good'
        return run

    def again(self, modules, without, words):
        self.modules, self.without, self.words = modules, without, words
        for path in modules:
            self.known.add(found_modules.digest(path))
        return True

    def go(self, trial, again=None):
        return found_modules.until_all_is_there(self.work, 'game', [], trial, again or self.again)

    def test_nothing_is_missing(self):
        self.assertEqual(self.go(self.trial([])), 'good')
        self.assertEqual(self.tried, 1)

    def test_one_after_another(self):
        self.failing = True
        self.assertEqual(self.go(self.trial([b'one', b'two'])), 'good')
        self.assertEqual(self.tried, 3)
        self.assertEqual(os.path.basename(self.modules[0]), 'part.dll')
        self.assertTrue(self.words.startswith('Once more, with part.dll, '))
        self.assertEqual(len({os.path.basename(m) for m in self.modules}), 2)    # both were called part.dll

    def test_another_one_each_time(self):
        made = iter(range(100))
        self.assertEqual(self.go(self.trial(lambda: [b'%d' % next(made)])), 'poor')
        self.assertEqual(self.tried, found_modules.ROUNDS + 1)

    def test_it_stops_in_a_dll(self):
        self.without = []

        def trial():
            self.tried += 1
            if 'guard.dll' in self.without:
                return 'good'
            os.makedirs(self.kept, exist_ok=True)
            with open(os.path.join(self.kept, 'stopped.txt'), 'w') as f:
                f.write('guard.dll\n')
            raise ValueError('it stopped')
        self.assertEqual(self.go(trial), 'good')
        self.assertEqual((self.tried, self.modules, self.words), (2, [], 'Once more, without guard.dll'))
        self.without = []
        asked = write_fixture(self.work, 'guard.dll')   # by the recipe
        with self.assertRaises(ValueError):
            found_modules.until_all_is_there(self.work, 'game', [asked], trial, self.fail)

    def test_a_program_that_it_started(self):
        there, asked = set(), []

        def trial():
            self.tried += 1
            if there:
                return 'good'
            os.makedirs(self.kept, exist_ok=True)
            with open(os.path.join(self.kept, 'programs.txt'), 'w') as f:
                f.write(f'helper\t{self.work}/home/Library/Application Support/game/game/bin/engine.exe\npart\t/somewhere/else.exe\nother\t/x.exe\nbroken\n')
            raise ValueError('it stopped')

        def also(programs):
            asked.append(programs)
            there.update(programs)
            return True
        self.assertEqual(found_modules.until_all_is_there(self.work, 'game', [], trial, self.fail, also=also), 'good')
        self.assertEqual((self.tried, asked), (2, [[('helper', 'bin/engine.exe')]]))
        there.clear()
        with self.assertRaises(ValueError):     # it cannot be converted: the reason of the trial stays
            found_modules.until_all_is_there(self.work, 'game', [], trial, self.fail, also=lambda programs: False)

    def test_it_cannot_be_converted(self):
        self.assertEqual(self.go(self.trial([b'one']), lambda *how: False), 'poor')
        self.failing = True
        with self.assertRaises(ValueError):
            self.go(self.trial([b'one']), lambda *how: False)

    def test_microsofts_is_not_converted(self):
        library = b'MZ' + record('MSVCP90.DLL')
        self.assertEqual(self.go(self.trial([library], '/tmp/msvcp90.dll'), self.fail), 'poor')     # it did without
        self.failing = True
        with self.assertRaises(ValueError):
            self.go(self.trial([library], '/tmp/msvcp90.dll'), self.fail)
        with self.assertRaises(KeyError) as why:
            found_modules.until_all_is_there(self.work, 'game', [], self.trial([library], '/tmp/msvcp90.dll'), self.fail, lambda names: KeyError(*names))
        self.assertEqual(why.exception.args, ('msvcp90.dll',))
        self.assertEqual(self.go(self.trial([b'MZ' + record('MSVCP90.DLL', 'A small company')], '/tmp/msvcp90.dll')), 'good')   # a game's own with that name

    def test_what_turned_up_while_playing(self):
        support, kept = os.path.join(self.work, 'support'), os.path.join(self.work, 'support/game/not converted')
        os.makedirs(kept)
        self.assertEqual((found_modules.Play(support, 'game').modules(self.work, []), found_modules.Play(None, 'game').modules(self.work, [])), ([], []))
        found_modules.Play(support, 'game').done()
        self.assertEqual(os.listdir(kept), [])      # nothing to remember
        shas = [hashlib.sha256(data).hexdigest() for data in (b'late', b'guard')]
        for sha, data, name in zip(shas, (b'late', b'guard'), ('late.dll', 'guard.dll')):
            with open(os.path.join(kept, sha + '.dll'), 'wb') as f:
                f.write(data)
            with open(os.path.join(kept, 'list.txt'), 'a') as f:
                f.write(f'{sha} /tmp/{name}\n')
        with open(os.path.join(kept, 'programs.txt'), 'w') as f:
            f.write(f'part\t{support}/game/game/bin/level.exe\npart\t/somewhere/else.exe\n')
        with open(os.path.join(kept, 'stopped.txt'), 'w') as f:
            f.write('guard.dll\n')
        play = found_modules.Play(support, 'game')
        self.assertEqual([os.path.basename(m) for m in play.modules(self.work, [])], ['late.dll', 'guard.dll'])    # no making had it yet, so it is not to blame
        self.assertEqual(play.programs(), [('part', 'bin/level.exe')])
        play.done()
        with open(os.path.join(kept, 'tried.txt')) as f:
            self.assertEqual(f.read(), f'{shas[0]} /tmp/late.dll\n{shas[1]} /tmp/guard.dll\npart\t{support}/game/game/bin/level.exe\npart\t/somewhere/else.exe\n')
        with open(os.path.join(kept, 'stopped.txt'), 'w') as f:       # the game with it stopped in it
            f.write('guard.dll\n')
        for _ in range(2):      # and from then on it stays out
            play = found_modules.Play(support, 'game')
            self.assertEqual([os.path.basename(m) for m in play.modules(self.work, [])], ['late.dll'])
            play.done()
            self.assertFalse(os.path.exists(os.path.join(kept, 'stopped.txt')))

        def trial():        # one that is in the new app already is no news, and goes when the game stops in it
            self.tried += 1
            if self.tried > 1:
                return 'good'
            os.makedirs(self.kept)
            with open(os.path.join(self.kept, 'stopped.txt'), 'w') as f:
                f.write('late.dll\n')
            raise ValueError('it stopped')
        extra = found_modules.Play(support, 'game').modules(self.work, [])
        self.assertEqual(found_modules.until_all_is_there(self.work, 'game', [], trial, self.again, extra=extra), 'good')
        self.assertEqual((self.modules, self.without), (extra, ['late.dll']))

    def test_a_copy_that_is_not_what_it_says(self):
        def trial():
            os.makedirs(self.kept, exist_ok=True)
            for sha, data in (('0' * 64, b'one'), ('../' + 'a' * 61, b'two')):
                with open(os.path.join(self.kept, os.path.basename(sha) + '.dll'), 'wb') as f:
                    f.write(data)
                with open(os.path.join(self.kept, 'list.txt'), 'a') as f:
                    f.write(sha + ' /tmp/part.dll\n')
            return 'poor'
        self.assertEqual(self.go(trial, self.fail), 'poor')


class PlacesInTheProgram(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.work, self.exe = folder.name, write_fixture(folder.name, 'game.exe')
        import pefile
        with pefile.PE(self.exe, fast_load=True) as pe:
            self.base = pe.OPTIONAL_HEADER.ImageBase + pe.sections[0].VirtualAddress
            self.code = pe.get_data(pe.sections[0].VirtualAddress, 48)
        self.recipe = {'starts': [hex(self.base + 32)]}
        self.starts = found_modules.Starts(self.recipe, self.exe)

    def write(self, kept, lines):
        os.makedirs(kept, exist_ok=True)
        with open(os.path.join(kept, 'starts.txt'), 'w') as f:
            f.writelines(f'{hex(at)} {code.hex()}\n' for at, code in lines)

    def test_only_what_the_file_holds_too(self):
        self.assertEqual(self.starts.new(self.work), [])
        self.write(self.work, [(self.base + 1, self.code[1:17]), (self.base + 1, self.code[1:17]), (self.base + 2, b'written by game!'), (self.base + 32, self.code[32:48]), (0x7fff0000, bytes(16))])
        self.assertEqual(self.starts.new(self.work), [hex(self.base + 1)])

    def test_the_trial_reached_one(self):
        kept, converted = os.path.join(self.work, 'home/Library/Application Support/game/not converted'), []

        def trial():
            if len(converted) < 2:      # each time another one
                self.write(kept, [(self.base + len(converted), self.code[len(converted):len(converted) + 16])])
            return 'good'
        again = lambda *how: converted.append(list(self.recipe['starts'])) or True
        self.assertEqual(found_modules.until_all_is_there(self.work, 'game', [], trial, again, starts=self.starts), 'good')
        self.assertEqual(converted, [[hex(self.base + 32), hex(self.base)]])        # once for those alone
        self.recipe['starts'] = [hex(self.base + 32)]
        converted.clear()
        self.assertEqual(found_modules.until_all_is_there(self.work, 'game', [], trial, lambda *how: False, starts=self.starts), 'good')
        self.assertEqual(self.recipe['starts'], [hex(self.base + 32)])      # it could not be converted with that one

    def test_the_player_reached_one(self):
        self.write(os.path.join(self.work, 'game/not converted'), [(self.base + 1, self.code[1:17])])
        del self.recipe['starts']
        said, play = [], found_modules.Play(self.work, 'game')

        def code(modules):
            if self.recipe.get('starts') and self.fails:
                raise make_problem()
            return list(self.recipe.get('starts', []))

        def make_problem():
            why = ValueError('no')
            why.detail = ''
            return why
        self.fails = False
        self.assertEqual(play.convert(self.work, [], lambda path: True, code, lambda **more: said.append(more), ValueError, self.starts), ([hex(self.base + 1)], []))
        late = write_fixture(self.work, 'late.dll')
        with open(late, 'rb') as f:
            sha = hashlib.sha256(f.read()).hexdigest()
        os.rename(late, os.path.join(self.work, 'game/not converted', sha + '.dll'))
        with open(os.path.join(self.work, 'game/not converted/list.txt'), 'w') as f:
            f.write(f'{sha} /tmp/late.dll\n')
        del self.recipe['starts']
        both = found_modules.Play(self.work, 'game').convert(self.work, [], lambda path: True, code, lambda **more: said.append(more), ValueError, self.starts)
        self.assertEqual((both[0], [os.path.basename(m) for m in both[1]]), ([hex(self.base + 1)], ['late.dll']))      # a DLL and a place
        del self.recipe['starts']
        self.fails = True
        self.assertEqual(play.convert(self.work, [], lambda path: True, code, lambda **more: said.append(more), ValueError, self.starts), ([], []))
        self.assertEqual((len(said), 'starts' in self.recipe), (1, False))


class AfterTheTrial(unittest.TestCase):
    def test_what_the_trial_lacked_is_still_there_when_its_folder_is_gone(self):
        import make_game
        with tempfile.TemporaryDirectory() as base:
            work, runner, dll, own = os.path.join(base, 'work'), os.path.join(base, 'game'), b'MZ a DLL of the game', '$HOME/Library/Application Support/demo'
            sha = hashlib.sha256(dll).hexdigest()
            os.makedirs(work)
            with open(runner, 'w') as f:
                f.write(f'''#!/bin/sh
mkdir -p "{own}/not converted"
printf '{dll.decode()}' > "{own}/not converted/{sha}.dll"
echo '{sha} /game/driver.dll' > "{own}/not converted/list.txt"
printf 'part\\t%s/game/other.exe\\n' "{own}" > "{own}/not converted/programs.txt"
exit 3
''')
            os.chmod(runner, 0o755)
            recipe = {'id': 'demo', 'title': 'Demo', 'picture': {'at': 100, 'timeout': 20}}
            with self.assertRaises(make_game.Problem):      # also when the game ends badly for want of it
                make_game.try_out(recipe, runner, work)
            home = os.path.join(work, 'home')
            self.assertEqual([os.path.basename(path) for path in found_modules.Trials(work, []).new(home, 'demo')], ['driver.dll'])
            self.assertEqual(found_modules.programs_asked(home, 'demo'), [('part', 'other.exe')])


if __name__ == '__main__':
    unittest.main()
