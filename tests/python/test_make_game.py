#!/usr/bin/env python3
"""Homeport's make_game.py: recipes, ranking, unpacking, copying, previews, tools, stop cleanup and refresh.
Uses only the Python standard library and macOS's own sips, so it runs with system python3 or .venv python."""
import copy, fnmatch, hashlib, json, os, plistlib, shutil, signal, struct, subprocess, sys, tempfile, threading, time, unittest, zipfile, zlib
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
APP = os.path.join(ROOT, 'app')
if APP not in sys.path:
    sys.path.insert(0, APP)
import build_code
import make_game
import recipe_files

GOOD = [{'kind': 'processor', 'what': '32-bit x86', 'state': 'works', 'more': ''},
        {'kind': 'graphics', 'what': 'DirectDraw', 'state': 'partly', 'more': ''}]


def digest_bytes(data):
    return hashlib.sha256(data).hexdigest()


def write_png(path, colors, width=80, height=16):
    raw = bytearray()
    for _ in range(height):
        raw.append(0)
        for x in range(width):
            color = colors[min(x * len(colors) // width, len(colors) - 1)]
            raw += bytes(color)

    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data) & 0xffffffff)

    png = (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0))
           + chunk(b'IDAT', zlib.compress(bytes(raw))) + chunk(b'IEND', b''))
    with open(path, 'wb') as f:
        f.write(png)


def write_runner(path, copy_from=None, code=0):
    script = ['#!/bin/sh', 'prev=""', 'shot=""', 'for a in "$@"; do', '  if [ "$prev" = "--picture" ]; then shot="${a#*:}"; fi', '  prev="$a"', 'done']
    if copy_from:
        script.append('if [ -n "$shot" ]; then /bin/cp "%s" "$shot"; fi' % copy_from.replace('"', '\\"'))
    script.append('exit %d' % code)
    with open(path, 'w') as f:
        f.write('\n'.join(script) + '\n')
    os.chmod(path, 0o755)
    return path


class RecipeTests(unittest.TestCase):
    def setUp(self):
        self.valid, self.problems = make_game.load_recipes()

    def test_the_registered_recipes_are_valid(self):
        self.assertEqual(self.problems, [])
        self.assertLessEqual({'cavestory', 'chocolatedoom', 'dietoplay', 'lofiroom', 'murk', 'openttd', 'silksong', 'skifree', 'tensecondmixtape', 'tinykingdom', 'tumiki', 'untitledhook'}, {r['id'] for r in self.valid})
        for recipe in self.valid:
            self.assertEqual(make_game.validate_recipe(recipe), [], recipe['id'])
        self.assertEqual(make_game.recipes(), self.valid)

    def test_invalid_recipes_are_rejected(self):
        base = copy.deepcopy(self.valid[0])

        def bad(mutator, word):
            recipe = copy.deepcopy(base)
            mutator(recipe)
            problems = make_game.validate_recipe(recipe)
            self.assertTrue(any(word in p for p in problems), (word, problems))

        bad(lambda r: r.pop('id'), 'id')
        bad(lambda r: r.update(id='Bad Id'), 'id')
        bad(lambda r: r.update(year='2004'), 'year')
        bad(lambda r: r.update(extra=1), 'unknown field')
        bad(lambda r: r['program'].update(sha256='abc'), 'program.sha256')
        bad(lambda r: r['program'].update(path='../Game.exe'), 'program.path')
        bad(lambda r: r['program'].update(nope=1), 'unknown program field')
        bad(lambda r: r.update(files=['/abs/file']), 'files')
        bad(lambda r: r.update(files=['data/../x']), 'files')
        bad(lambda r: r.update(may_lack='x'), 'may_lack')
        bad(lambda r: r.update(start_in='a/../b'), 'start_in')
        bad(lambda r: r.update(higher_level_device='yes'), 'higher_level_device')
        bad(lambda r: r['picture'].update(options=['--answer', '0:Yes']), '--answer')
        bad(lambda r: r['picture'].update(options=['--answer']), '--answer')
        bad(lambda r: r.update(starts=['401000']), 'starts')
        bad(lambda r: r.update(args=['ok', 3]), 'args')
        bad(lambda r: r.update(modules=['/plugins/a.dll']), 'modules')
        bad(lambda r: r.update(keys=[['a']]), 'keys')
        bad(lambda r: r['download'].update(url='file:///tmp/x.zip'), 'download.url')
        bad(lambda r: r['download'].update(sha256='xyz'), 'download.sha256')
        bad(lambda r: r['download'].update(extra=1), 'unknown download field')
        bad(lambda r: r['picture'].update(mode='loose'), 'picture.mode')
        bad(lambda r: r['picture'].update(required='yes'), 'picture.required')
        bad(lambda r: r['picture'].pop('at'), 'picture.at')
        bad(lambda r: r.pop('exit_codes'), 'exit_codes')
        bad(lambda r: r.update(tint='GGGGGG'), 'tint')

    def test_new_optional_fields_are_valid(self):
        recipe = {
            'id': 'future-game', 'title': 'Future Game', 'maker': 'Someone', 'year': 2030,
            'about': 'A game with every schema feature.', 'known': '',
            'program': {'path': 'bin/Game.exe', 'sha256': '0' * 64, 'version': '1.0'},
            'files': ['Data-*/**', '*.dat'], 'may_lack': ['*.dat'], 'start_in': 'bin',
            'starts': ['0x401000'], 'args': ['--flag'], 'modules': ['plugins/*.dll'],
            'keys': [],
            'picture': {'at': 1000, 'options': [], 'timeout': 30, 'mode': 'warn'},
            'exit_codes': [0],
        }
        self.assertEqual(make_game.validate_recipe(recipe), [])
        recipe.pop('download', None)
        self.assertEqual(make_game.validate_recipe(recipe), [])

    def test_load_recipes_surfaces_broken_files(self):
        with tempfile.TemporaryDirectory() as folder:
            with open(os.path.join(folder, 'good.json'), 'w') as f:
                json.dump(self.valid[0], f)
            broken = copy.deepcopy(self.valid[1])
            broken['program']['sha256'] = 'nothex'
            with open(os.path.join(folder, 'broken.json'), 'w') as f:
                json.dump(broken, f)
            with open(os.path.join(folder, 'bad.json'), 'w') as f:
                f.write('{not json')
            duplicate = copy.deepcopy(self.valid[0])
            with open(os.path.join(folder, 'dup.json'), 'w') as f:
                json.dump(duplicate, f)
            valid, problems = make_game.load_recipes(folder)
            self.assertEqual([r['id'] for r in valid], ['cavestory'])
            self.assertEqual(len(problems), 3)
            joined = '\n'.join(problems)
            self.assertIn('broken.json', joined)
            self.assertIn('bad.json', joined)
            self.assertIn('dup.json', joined)
            self.assertIn('also used by', joined)


class CopyTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = os.path.join(self.temp.name, 'game')
        self.to = os.path.join(self.temp.name, 'appgame')
        os.makedirs(self.to)

    def tearDown(self):
        self.temp.cleanup()

    def put(self, name, data=b'x'):
        path = os.path.join(self.root, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(data)

    def test_directory_globs_modules_and_may_lack(self):
        for name in ('Data-A/inner/a.txt', 'Data-B/b.txt', 'Other/c.txt', 'plugins/Foo.dll',
                     'plugins/Sub/Bar.dll', 'save.dat', 'Game.exe'):
            self.put(name)
        recipe = {
            'program': {'path': 'Game.exe'},
            'files': ['Data-*/**', '*.dat', 'missing/*.txt'],
            'may_lack': ['missing/*.txt'],
            'start_in': 'bin',
            'modules': ['plugins/*.dll', 'plugins/*/*.dll'],
        }
        modules = make_game.copy_game(recipe, self.root, self.to)
        self.assertEqual(sorted(os.path.basename(m) for m in modules), ['Bar.dll', 'Foo.dll'])
        self.assertTrue(all(os.path.isabs(m) for m in modules))
        for rel in ('Data-A/inner/a.txt', 'Data-B/b.txt', 'save.dat', 'plugins/Foo.dll', 'plugins/Sub/Bar.dll'):
            self.assertTrue(os.path.isfile(os.path.join(self.to, rel)), rel)
        self.assertFalse(os.path.exists(os.path.join(self.to, 'Other/c.txt')))
        self.assertTrue(os.path.isdir(os.path.join(self.to, 'bin')))

    def test_patterns_reach_the_depth_they_say(self):
        names = ['Game.exe', 'top.dat', 'Data/one.dat', 'Data/In/two.DAT', 'Data/In/Deep/three.dat', 'Data/In/note.txt', 'Data2/four.dat', 'a[1].txt']
        for name in names: self.put(name)
        for pattern, wanted in (
                ('**', names), ('**/*.dat', [n for n in names if n.lower().endswith('.dat')]), ('*.dat', ['top.dat']), ('*/*.dat', ['Data/one.dat', 'Data2/four.dat']),
                ('data/**', names[2:6]), ('data/**/*.dat', names[2:5]), ('data/**/deep/*', ['Data/In/Deep/three.dat']), ('**/in/**', names[3:6]), ('data*/**', names[2:7]),
                ('data*/*', ['Data/one.dat', 'Data2/four.dat']), ('**/one.dat', ['Data/one.dat']), ('data**', names[2:7]), ('data?/*', ['Data2/four.dat']),
                ('data[1-3]/*', ['Data2/four.dat']), ('data[!1]/*', ['Data2/four.dat']), ('a[[]1].txt', ['a[1].txt']), ('data', [])):
            with self.subTest(pattern=pattern):
                everything = recipe_files.game_files({'files': [pattern]}, self.root)
                self.assertEqual(sorted(recipe_files.choose_files(pattern, everything)), sorted(wanted))

    def test_the_shipped_recipes_take_what_they_took(self):
        def before(pattern, everything):  # how patterns were read when these recipes were written
            depth = None if '**' in pattern else pattern.count('/')
            return [f for f in everything if fnmatch.fnmatchcase(f.lower(), pattern.replace('**', '*').lower()) and depth in (None, f.count('/'))]

        for name in sorted(os.listdir(os.path.join(APP, 'games'))):
            with open(os.path.join(APP, 'games', name), encoding='utf-8') as f: recipe = json.load(f)
            patterns = recipe.get('files', []) + recipe.get('modules', [])
            everything = {'Game.exe', 'other.dat', 'Other/x/y.dll'}
            for pattern in patterns:  # files that fit, one folder deeper, and ones that almost do
                plain = pattern.replace('**', 'any').replace('*', 'some')
                everything |= {plain, plain.upper(), f'{plain}/deeper/file.dat', f'more/{plain}', f'{plain}x', 'x' + plain}
            for pattern in patterns:
                with self.subTest(recipe=name, pattern=pattern):
                    self.assertEqual(recipe_files.choose_files(pattern, sorted(everything)), before(pattern, sorted(everything)))
                    self.assertTrue(before(pattern, everything))

    def test_missing_files_and_modules_fail(self):
        self.put('Game.exe')
        with self.assertRaises(make_game.Problem) as caught:
            make_game.copy_game({'program': {'path': 'Game.exe'}, 'files': ['data/missing.bin']}, self.root, self.to)
        self.assertIn('Some of the game\'s files are missing.', str(caught.exception))
        with self.assertRaises(make_game.Problem) as caught:
            make_game.copy_game({'program': {'path': 'Game.exe'}, 'files': [], 'modules': ['plugins/*.dll']}, self.root, self.to)
        self.assertIn('Some of the game\'s programs are missing.', str(caught.exception))

    def test_may_lack_wildcard(self):
        self.put('Game.exe')
        make_game.copy_game({'program': {'path': 'Game.exe'}, 'files': ['save-*.dat'], 'may_lack': ['save-*.dat']}, self.root, self.to)

    def test_make_code_passes_modules_args_starts_and_emits_diagnostics(self):
        os.makedirs(self.root)
        exe = os.path.join(self.root, 'Game.exe')
        with open(exe, 'wb') as f:
            f.write(b'MZ')
        module = os.path.join(self.root, 'plugins', 'Child.dll')
        os.makedirs(os.path.dirname(module))
        with open(module, 'wb') as f:
            f.write(b'MZ')
        work = os.path.join(self.temp.name, 'work')
        os.makedirs(work)
        commands, lines = [], []

        def fake_run(*command, **options):
            commands.append(list(command))
            if command[2].endswith('convert_alone.py'):
                code = command[4]
                os.makedirs(code, exist_ok=True)
                with open(os.path.join(code, 'test.c'), 'w') as f:
                    f.write('/* test */\n')
                with open(code + '.log', 'w') as f:
                    f.write('0x401000 push\n0x401010 call\n')
                return '3 functions, 9 instructions, 2 instructions not translated\n'
            if '-c' in command:
                with open(command[command.index('-o') + 1], 'w') as f:
                    f.write('object')
            return ''

        recipe = {'id': 'demo', 'program': {'path': 'demo.exe'}, 'start_in': 'bin', 'args': ['--flag'], 'starts': ['0x401000']}
        with mock.patch.object(make_game, 'run', side_effect=fake_run), \
                mock.patch.object(make_game, 'bundled', side_effect=lambda *parts: os.path.join('/fake', *parts)), \
                mock.patch.object(make_game, 'say', side_effect=lambda **what: lines.append(what)), \
                mock.patch.object(build_code, 'loosen') as loosen:
            library = make_game.make_code(recipe, exe, work, [module])
            compiled = lambda: [os.path.basename(c[c.index('-c') + 1]) for c in commands if '-c' in c]
            self.assertEqual(sorted(compiled()), ['names.c', 'test.c'])
            linked = commands[-1][-2:]
            self.assertTrue(all(os.path.isfile(path) for path in linked))
            make_game.make_code(recipe, exe, work, [module, module])  # after a trial showed another DLL
            self.assertEqual((sorted(compiled()), commands[-1][-2:]), (['names.c', 'test.c'], linked))
        self.assertTrue(library.endswith('libgame.dylib'))
        self.assertEqual(loosen.call_count, 2)
        convert = [c for c in commands if c[2].endswith('convert_alone.py')][0]
        self.assertIn('--flag', convert)
        self.assertEqual(convert[convert.index('--module') + 1], module)
        self.assertEqual(convert[convert.index('--start') + 1], '0x401000')
        report_line = [l for l in lines if 'report' in l][0]
        self.assertIn('2 instructions not translated', report_line['report'])
        self.assertEqual(report_line['untranslated'], ['0x401000 push', '0x401010 call'])


class RefusalTests(unittest.TestCase):
    def make_app(self, found, **options):
        with mock.patch.object(make_game, 'findings', return_value=found), mock.patch.object(make_game, 'say', side_effect=InterruptedError), tempfile.TemporaryDirectory() as work:
            make_game.make_app({'title': 'Demo'}, '/copy', '/copy/Game.exe', work, **options)

    def test_the_check_is_asked_before_anything_is_built(self):
        for kind, what, may_try in (('graphics', 'Vulkan', True), ('processor', '.NET', False), ('protection', 'code that is packed or encrypted', False)):
            found = [{'kind': kind, 'what': what, 'state': 'missing', 'more': ''}]
            with self.assertRaises(make_game.Problem) as caught:
                self.make_app(found)
            self.assertEqual(caught.exception.anyway, may_try)
            with self.assertRaises(InterruptedError if may_try else make_game.Problem):  # the first step is said, or it stays a refusal
                self.make_app(found, anyway=True)
        with self.assertRaises(InterruptedError):
            self.make_app([])

    def test_what_a_dll_of_the_recipe_needs_is_asked_too(self):
        """Microsoft's libraries, which are not converted. What the program itself needs is refused before the first step."""
        runtime = [{'kind': 'runtime', 'what': 'msvcp90.dll', 'state': 'missing', 'more': "This game needs Microsoft's msvcp90.dll. Its terms do not allow it."}]
        with self.assertRaises(make_game.Problem) as caught:
            self.make_app(runtime, anyway=True)
        self.assertEqual((str(caught.exception), caught.exception.detail), ("This game needs Microsoft's msvcp90.dll.", 'Its terms do not allow it.'))
        asked = []
        recipe = {'title': 'Demo', 'id': 'demo', 'program': {'path': 'Game.exe'}, 'files': [], 'modules': ['driver.dll', 'extra/*.dll']}
        with tempfile.TemporaryDirectory() as root, tempfile.TemporaryDirectory() as work:
            for name in ('Game.exe', 'driver.dll', 'extra/one.dll'):
                os.makedirs(os.path.dirname(os.path.join(root, name)), exist_ok=True)
                with open(os.path.join(root, name), 'wb') as f:
                    f.write(b'MZ')
            with mock.patch.object(make_game, 'findings', return_value=[]), mock.patch.object(make_game, 'say'), \
                    mock.patch.object(make_game, 'make_code', side_effect=InterruptedError), \
                    mock.patch.object(make_game, 'capture', side_effect=lambda command, env, wait: (asked.append(command), (0, '["mfc71.dll"]\n', False))[1]), \
                    self.assertRaises(make_game.Problem) as caught:
                make_game.make_app(recipe, root, os.path.join(root, 'Game.exe'), work)
        self.assertEqual(str(caught.exception), "This game needs Microsoft's mfc71.dll.")
        self.assertEqual([os.path.basename(p) for p in asked[0][-3:]], ['--lacking', 'Game.exe', 'driver.dll'])

    def test_a_refusal_of_the_converter_is_a_sentence(self):
        with tempfile.TemporaryDirectory() as folder:
            exe, parts = os.path.join(folder, 'My: Games', 'Game.exe'), os.path.join(folder, 'parts')
            os.makedirs(os.path.dirname(exe))
            os.makedirs(os.path.join(parts, 'convert'))
            shutil.copy(os.path.join(APP, 'convert_alone.py'), parts)
            for name, text in ((exe, 'MZ'), ('calls.json', '{"bridge": [], "bridge64": []}'), ('convert64.py', ''),
                               ('convert.py', 'import sys\ndef main():\n    print("a warning")\n    sys.exit(f"{sys.argv[1]}: .NET program: it needs a .NET runtime, not machine-code conversion")\n')):
                with open(os.path.join(parts, 'convert', name), 'w') as f:
                    f.write(text)
            with self.assertRaises(make_game.Problem) as caught:
                make_game.run(sys.executable, '-B', os.path.join(parts, 'convert_alone.py'), exe, os.path.join(folder, 'code'), refused=make_game.REFUSED)
        self.assertEqual(str(caught.exception), 'Homeport cannot convert Game.exe.')
        self.assertEqual(caught.exception.detail, '.NET program: it needs a .NET runtime, not machine-code conversion.')

    def test_only_what_the_converter_says_is_a_refusal(self):
        with self.assertRaises(make_game.Problem) as caught:
            make_game.run('/bin/sh', '-c', 'echo Traceback; exit 1', refused=make_game.REFUSED)
        self.assertEqual(str(caught.exception), 'Something went wrong while making the app.')


class BuildTests(unittest.TestCase):
    """app/build_code.py: which kind of program it is, and many compilers at once."""
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name

    def put(self, name, data):
        path = os.path.join(self.folder, name)
        with open(path, 'wb') as f:
            f.write(data)
        return path

    def program(self, machine):
        return self.put('Game.exe', b'MZ' + b'\0' * 0x3a + struct.pack('<I', 0x80) + b'\0' * 0x40 + b'PE\0\0' + struct.pack('<H', machine) + b'\0' * 99)

    def test_the_header_says_which_kind_it_is(self):
        self.assertTrue(build_code.is_64_bit(self.program(0x8664)))
        for path in (self.program(0x14c), self.program(0xaa64), self.put('short', b'MZ'), os.path.join(self.folder, 'none')):
            self.assertFalse(build_code.is_64_bit(path))

    def test_only_64_bit_code_gets_the_table_of_images(self):
        wide, old = build_code.names('demo', 'bin', True), build_code.names('demo', '', False)
        self.assertIn('kit_program_name[] = "demo"', wide)
        self.assertIn('kit_start_folder[] = "bin"', wide)
        self.assertIn('guest_image_table', wide)
        self.assertNotIn('guest_image', old)

    def test_code_that_is_not_optimized_can_round(self):
        text = build_code.names('demo', '', False)
        self.assertIn('double roundeven(double x)', text)
        self.assertIn('float roundevenf(float x)', text)

    def test_the_kit_learns_the_program_s_own_file(self):
        self.assertIn(r'kit_program_file[] = "bin/The \042Game\042.exe"', build_code.names('demo', '', False, 'bin/The "Game".exe'))
        self.assertIn(r'kit_program_file[] = "\343\202\206.exe"', build_code.names('demo', '', False, '\u3086.exe'))

    def test_a_device_for_a_higher_level_is_a_setting(self):
        self.assertNotIn('kit_higher_level_device', build_code.names('demo', '', True))
        self.assertIn('const int kit_higher_level_device = 1;', build_code.names('demo', '', True, higher_level=True))

    def test_a_function_with_very_many_jumps_is_not_optimized(self):
        """Only that one: the functions before and behind it are built as usual."""
        body = lambda name, jumps: f'void {name}(Cpu *c)\n{{\n' + 'L_1:;\n    if (c) { goto L_1; }\n' * jumps + '}\n'
        large, small = body('sub_2', build_code.MOST_JUMPS + 1), body('sub_1', build_code.MOST_JUMPS // 2)
        for text, marked in ((small + large + small, len(large)), (small * 3, 0)):
            path = self.put('large.c', ('#include "guest.h"\n' + text).encode())
            self.assertEqual(build_code.relieve(path), marked)
            expected = small + build_code.PLAIN + large + build_code.USUAL + small if marked else text
            with open(path) as f:
                self.assertEqual(f.read(), '#include "guest.h"\n' + expected)

    def test_every_file_is_built_once_the_largest_first(self):
        for name, size in (('small.c', 10), ('large.c', 900), ('middle.c', 100), ('code.h', 50), ('notes.txt', 5000)):
            self.put(name, b'x' * size)
        order, parts = [], []
        made = build_code.compile_all(self.folder, order.append, parts.append, jobs=1)
        self.assertEqual((order, made), (['large.c', 'middle.c', 'small.c'],) * 2)
        self.assertEqual((parts[-1], parts), (1, sorted(parts)))

    def test_what_is_compiled_is_used_again_only_when_nothing_in_it_changed(self):
        with tempfile.TemporaryDirectory() as root:
            code, program, made = os.path.join(root, 'code'), os.path.join(root, 'program.exe'), []
            os.makedirs(code)

            def put(name, text):
                with open(os.path.join(code, name), 'w') as f:
                    f.write(text)

            def make(path):
                made.append(path)
                with open(path, 'w') as f:
                    f.write('object')

            def objects():
                """How many of a.c and names.c are compiled now."""
                before, built = len(made), build_code.Built(os.path.join(root, 'built'), code, program)
                both = [built.object(name, make) for name in ('a.c', 'names.c')]
                self.assertTrue(all(os.path.isfile(path) for path in both) and both[0] != both[1])
                return len(made) - before
            put('a.c', 'int a;'), put('names.c', '.incbin "program.exe"'), put('code.h', '#define A 1'), put('../program.exe', 'MZ')
            self.assertEqual((objects(), objects()), (2, 0))
            put('a.c', 'int b;')
            self.assertEqual((objects(), objects()), (1, 0))
            put('../program.exe', 'MZ, another')
            self.assertEqual((objects(), objects()), (1, 0))
            put('code.h', '#define A 2')
            self.assertEqual((objects(), objects()), (2, 0))

            def fails(path):
                make(path)
                raise OSError('stopped')
            put('a.c', 'int c;')
            built = build_code.Built(os.path.join(root, 'built'), code, program)
            self.assertRaises(OSError, built.object, 'a.c', fails)  # half an object is never used
            self.assertEqual(objects(), 1)

    def test_compilers_share_the_memory(self):
        for i in range(12):
            self.put(f'{i}.c', b'x' * 1000)
        lock, now, seen = threading.Lock(), [0], []

        def build(name):
            with lock:
                now[0] += 1
                seen.append(now[0])
            time.sleep(.01)
            with lock:
                now[0] -= 1
        each = build_code.COMPILER + build_code.PER_BYTE * 1000
        build_code.compile_all(self.folder, build, lambda part: None, build_code.Room(each * 3), jobs=8)
        self.assertEqual((len(seen), max(seen)), (12, 3))
        seen.clear()        # a file that wants more than there is still gets its turn, alone
        build_code.compile_all(self.folder, build, lambda part: None, build_code.Room(each // 2), jobs=8)
        self.assertEqual((len(seen), max(seen)), (12, 1))

    def test_a_failure_begins_nothing_more(self):
        for i in range(40):
            self.put(f'{i:02}.c', b'x')
        begun = []

        def build(name):
            begun.append(name)
            time.sleep(.01)
            raise make_game.Problem('no')
        with self.assertRaises(make_game.Problem):
            build_code.compile_all(self.folder, build, lambda part: None, jobs=2)
        self.assertLess(len(begun), 10)

    def cores(self, said, cpus=10):
        """What HOMEPORT_JOBS comes to on a Mac with so many cores. None: it is not set."""
        clean = {k: v for k, v in os.environ.items() if k != 'HOMEPORT_JOBS'}
        with mock.patch.object(os, 'cpu_count', return_value=cpus), mock.patch.dict(os.environ, clean if said is None else dict(clean, HOMEPORT_JOBS=said), clear=True):
            return build_code.cores()

    def test_the_number_of_compilers_is_the_player_s_to_set(self):
        """Usually all cores but two. It can be lower or higher, and never none or more than there are cores."""
        for said, jobs in ((None, 8), ('3', 3), ('1', 1), ('9', 9), ('10', 10), ('11', 10), ('99', 10), ('9' * 30, 10), ('0', 1), ('-4', 1), ('-' + '9' * 30, 1),
                           ('', 8), ('many', 8), ('2.5', 8), ('inf', 8)):
            self.assertEqual(self.cores(said), jobs, said)
        self.assertEqual([self.cores(None, cpus) for cpus in (1, 2, 3, None)], [1, 1, 1, 1])
        self.assertEqual([self.cores('50', cpus) for cpus in (1, 2, None)], [1, 2, 2])

    def most_at_once(self, said, room):
        """How many compilers really ran beside each other, with 24 files of the same size."""
        for i in range(24):
            self.put(f'{i}.c', b'x' * 1000)
        lock, now, seen = threading.Lock(), [0], []

        def build(name):
            with lock:
                now[0] += 1
                seen.append(now[0])
            time.sleep(.03)
            with lock:
                now[0] -= 1
        with mock.patch.object(os, 'cpu_count', return_value=10), mock.patch.dict(os.environ, HOMEPORT_JOBS=said), mock.patch.object(build_code, 'memory', return_value=room):
            build_code.compile_all(self.folder, build, lambda part: None)
        self.assertEqual(len(seen), 24)
        return max(seen)

    def test_so_many_compilers_run_and_no_more_than_memory_has_room_for(self):
        each = build_code.COMPILER + build_code.PER_BYTE * 1000
        self.assertEqual([self.most_at_once(said, each * 100) for said in ('1', '3', '10')], [1, 3, 10])
        self.assertEqual([self.most_at_once(said, each * 2) for said in ('1', '3', '10', '999')], [1, 2, 2, 2])     # more of them do not get more

    def test_compilers_get_half_of_this_mac_s_memory_however_many_they_are(self):
        whole = os.sysconf('SC_PAGE_SIZE') * os.sysconf('SC_PHYS_PAGES')
        for said in ('1', '999'):
            with mock.patch.dict(os.environ, HOMEPORT_JOBS=said):
                self.assertEqual(build_code.memory(), whole // 2)


class ZipAndRankingTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.base = self.temp.name
        self.tmp = os.path.join(self.base, 'tmp')
        os.makedirs(self.tmp)
        self.old_tempdir = tempfile.tempdir
        tempfile.tempdir = self.tmp
        self.lines = []

    def tearDown(self):
        tempfile.tempdir = self.old_tempdir
        self.temp.cleanup()

    def exe_bytes(self, n, tag=0):
        return b'MZ' + bytes([tag & 0xff]) * max(n - 2, 0)

    def test_a_game_without_a_recipe_is_made_too(self):
        zpath = os.path.join(self.base, 'mystery.zip')
        with zipfile.ZipFile(zpath, 'w') as z:
            for name in ('Game/zzzGame.exe', 'Game/unins000.exe', 'Game/readme.txt'):
                z.writestr(name, self.exe_bytes(2000, len(name)))
        asked, support = [], os.path.join(self.base, 'support')

        def make_app(recipe, root, exe, work, anyway, support):
            asked.append((recipe, sorted(os.listdir(root)), os.path.basename(exe)))
            self.assertTrue(os.path.isfile(os.path.join(support, 'Homeport/Games/win-zzz-game.json')))     # the window can show it already
            raise InterruptedError
        with mock.patch.object(make_game, 'say', side_effect=lambda **what: self.lines.append(what)), mock.patch.object(make_game, 'make_app', side_effect=make_app):
            self.assertRaises(InterruptedError, make_game.make, zpath, os.path.join(self.base, 'out'), None, support)
        (recipe, files, exe), = asked
        self.assertEqual((recipe['title'], files, exe), ('zzz Game', ['readme.txt', 'unins000.exe', 'zzzGame.exe'], 'zzzGame.exe'))
        self.assertEqual(make_game.validate_recipe(recipe), [])
        self.assertIn({'game': 'win-zzz-game'}, self.lines)
        self.assertFalse([l for l in self.lines if 'checked' in l])
        self.assertEqual(os.listdir(self.tmp), [])

    def test_what_holds_no_game_is_told_before_the_temp_goes(self):
        zpath = os.path.join(self.base, 'mystery.zip')
        with zipfile.ZipFile(zpath, 'w') as z:
            z.writestr('Game/Setup.exe', self.exe_bytes(2000, 1))
            z.writestr('Game/unins000.exe', self.exe_bytes(100, 2))
        with mock.patch.object(make_game, 'findings', side_effect=lambda path: GOOD), \
                mock.patch.object(make_game, 'say', side_effect=lambda **what: self.lines.append(what)), \
                mock.patch.object(make_game, 'make_app', side_effect=AssertionError('must not build')):
            with self.assertRaises(make_game.Problem) as caught:
                make_game.make(zpath, os.path.join(self.base, 'out'), None)
        self.assertEqual(str(caught.exception), 'There is no game in there that Homeport can tell.')
        report, = [l['checked'] for l in self.lines if 'checked' in l]
        self.assertEqual((report['name'], report['kind'], report['programs']), ('mystery.zip', 'zip', []))
        self.assertIn('Game/Setup.exe', caught.exception.detail)
        self.assertEqual(os.listdir(self.tmp), [])  # the temp folder was cleaned even on the error path

    def test_multi_exe_ranking_prefers_the_game_over_helpers_and_by_size(self):
        folder = os.path.join(self.base, 'many')
        os.makedirs(folder)
        for name, size in (('unins000.exe', 50), ('GameLauncher.exe', 60), ('zeta.exe', 2000), ('alpha.exe', 100)):
            with open(os.path.join(folder, name), 'wb') as f:
                f.write(self.exe_bytes(size))
        with mock.patch.object(make_game, 'findings', side_effect=lambda path: GOOD):
            self.assertEqual(os.path.basename(make_game.find_game(folder, None)[2]), 'zeta.exe')

    def test_unknown_repack_zip_surfaces_repack_guidance_without_surveying(self):
        zpath = os.path.join(self.base, 'repack.zip')
        with zipfile.ZipFile(zpath, 'w') as z:
            z.writestr('Step 1 - Disable Defender.exe', b'MZ' + b'\0' * 100)
            z.writestr('Step 2 - Game.rar', b'Rar!\x1a\x07\x01\x00' + b'\0' * 100)
            z.writestr('Password.txt', b'Password: ocean\r\n')
        out = os.path.join(self.base, 'out')
        with mock.patch.object(make_game, 'findings', side_effect=AssertionError('must not survey a repack')), \
                mock.patch.object(make_game, 'say', side_effect=lambda **what: self.lines.append(what)), \
                mock.patch.object(make_game, 'make_app', side_effect=AssertionError('must not build')):
            with self.assertRaises(make_game.Problem):
                make_game.make(zpath, out, None)
        checked = [l['checked'] for l in self.lines if 'checked' in l]
        self.assertEqual(len(checked), 1)
        report = checked[0]
        self.assertEqual((report['name'], report['kind'], report['verdict']), ('repack.zip', 'zip', 'unpack'))
        self.assertEqual(report['title'], 'This is a repack, not the game')
        self.assertEqual(report['programs'], [])
        self.assertIn('Do not run', report['advice'][0])
        self.assertIn('unar/lsar', report['tools'])
        formats = ' '.join(layer['format'] for layer in report['layers'])
        self.assertIn('RAR5', formats)
        steps = '\n'.join(report['steps'])
        self.assertIn('Defender', steps)
        self.assertIn('lsar', steps)
        self.assertNotIn('ocean', steps)
        self.assertEqual(os.listdir(self.tmp), [])

    def test_unknown_zip_with_only_an_archive_still_explains_it(self):
        zpath = os.path.join(self.base, 'onlyrar.zip')
        with zipfile.ZipFile(zpath, 'w') as z:
            z.writestr('Game.rar', b'Rar!\x1a\x07\x01\x00' + b'\0' * 100)
        with mock.patch.object(make_game, 'findings', side_effect=AssertionError('must not survey')), \
                mock.patch.object(make_game, 'say', side_effect=lambda **what: self.lines.append(what)):
            with self.assertRaises(make_game.Problem) as caught:
                make_game.make(zpath, os.path.join(self.base, 'out'), None)
        self.assertIn('Game.rar', str(caught.exception))
        report = [l['checked'] for l in self.lines if 'checked' in l][0]
        self.assertEqual(report['verdict'], 'unpack')
        self.assertIn('RAR5', ' '.join(layer['format'] for layer in report['layers']))
        self.assertIn('unar/lsar', report['tools'])
        self.assertEqual(os.listdir(self.tmp), [])

    def test_find_game_matches_by_hash_and_sets_root(self):
        exe = os.path.join(self.base, 'copy', 'sub', 'Game.exe')
        os.makedirs(os.path.dirname(exe))
        data = self.exe_bytes(123)
        with open(exe, 'wb') as f:
            f.write(data)
        recipe = {'id': 'demo', 'title': 'Demo', 'program': {'path': 'sub/Game.exe', 'sha256': digest_bytes(data), 'version': '1'}}
        with mock.patch.object(make_game, 'recipes', return_value=[recipe]):
            found, root, path = make_game.find_game(os.path.join(self.base, 'copy'), None)
        self.assertEqual(found['id'], 'demo')
        self.assertEqual(root, os.path.join(self.base, 'copy'))
        self.assertEqual(path, exe)

    def test_zip_and_folder_limits(self):
        zpath = os.path.join(self.base, 'small.zip')
        with zipfile.ZipFile(zpath, 'w') as z:
            for i in range(3):
                z.writestr('f%d.txt' % i, b'x')
        with mock.patch.object(make_game, 'MOST_FILES', 2):
            with self.assertRaises(make_game.Problem) as caught:
                make_game.unpack(zpath, os.path.join(self.base, 'unpacked'))
            self.assertIn('too large', str(caught.exception))
        with mock.patch.object(make_game, 'MOST_BYTES', 2):
            with self.assertRaises(make_game.Problem) as caught:
                make_game.unpack(zpath, os.path.join(self.base, 'unpacked2'))
            self.assertIn('too large', str(caught.exception))
        folder = os.path.join(self.base, 'lots')
        os.makedirs(folder)
        for i in range(3):
            with open(os.path.join(folder, 'f%d.txt' % i), 'w') as f:
                f.write('x')
        with mock.patch.object(make_game, 'MOST_FILES', 2):
            with self.assertRaises(make_game.Problem) as caught:
                make_game.programs(folder)
            self.assertIn('too much in it', str(caught.exception))


class PreviewTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.work = os.path.join(self.temp.name, 'work')
        os.makedirs(self.work)
        self.ok_png = os.path.join(self.temp.name, 'ok.png')
        self.empty_png = os.path.join(self.temp.name, 'empty.png')
        write_png(self.ok_png, [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 255, 0)])
        write_png(self.empty_png, [(10, 10, 10)])

    def tearDown(self):
        self.temp.cleanup()

    def recipe(self, **picture):
        return {'id': 'preview', 'title': 'Preview Test', 'picture': {'at': 100, 'options': [], 'timeout': 5, **picture}, 'exit_codes': [0]}

    def runner(self, name, png=None, code=0):
        return write_runner(os.path.join(self.temp.name, name), png, code)

    def test_required_preview_succeeds(self):
        path, warnings = make_game.try_out(self.recipe(), self.runner('ok', self.ok_png), self.work)
        self.assertTrue(os.path.isfile(path))
        self.assertEqual(warnings, [])

    def test_a_trial_has_a_temporary_folder_of_its_own(self):
        runner = self.runner('leaves', self.ok_png)
        seen = os.path.join(self.temp.name, 'trial-folder.txt')
        with open(runner) as f:
            script = f.read()
        with open(runner, 'w') as f:
            f.write(script.replace('#!/bin/sh\n',
                f'#!/bin/sh\necho running > "${{TMPDIR:?}}/game.pid" || exit 9\nprintf "%s\\n" "$TMPDIR" > "{seen}"\n', 1))
        make_game.try_out(self.recipe(), runner, self.work)
        with open(seen) as f:
            temporary = f.read().strip()
        self.assertTrue(temporary.startswith('/tmp/homeport-trial-') or temporary.startswith(self.work))  # short for Windows' path limit
        self.assertFalse(os.path.exists(os.path.dirname(os.path.dirname(temporary))))  # removed with the trial

    def test_a_question_first_is_shown(self):
        runner = self.runner('asks', code=78)
        with open(runner) as f:
            script = f.read()
        with open(runner, 'w') as f:
            f.write(script.replace('exit 78', 'cat <<END\nmessage "Terms": Do you agree?\nthis hidden run ends at that box, as nobody has read it; the buttons are Yes, No. To press one: --answer 0:Terms=Yes\nEND\nexit 78'))
        with self.assertRaises(make_game.Problem) as caught:
            make_game.try_out(self.recipe(), runner, self.work)
        self.assertEqual((str(caught.exception), caught.exception.detail), ('Preview Test asks something first.', 'It says "Terms: Do you agree?" and offers Yes, No.'))

    def test_required_empty_picture_still_fails(self):
        with self.assertRaises(make_game.Problem) as caught:
            make_game.try_out(self.recipe(), self.runner('empty', self.empty_png), self.work)
        self.assertIn('did not start properly', str(caught.exception))
        self.assertIn('picture stayed empty', caught.exception.detail)

    def test_required_game_that_does_not_start_still_fails(self):
        with self.assertRaises(make_game.Problem) as caught:
            make_game.try_out(self.recipe(), self.runner('crash', None, 3), self.work)
        self.assertIn('did not start properly', str(caught.exception))
        self.assertIn('exit 3', caught.exception.detail)
        self.assertTrue(caught.exception.detail.startswith('It ended by itself with exit code 3.'), caught.exception.detail)
        with self.assertRaises(make_game.Problem) as caught:
            make_game.try_out(self.recipe(), self.runner('no-picture', None, 0), self.work)
        self.assertIn('did not start properly', str(caught.exception))

    def test_optional_and_warning_previews_return_a_warning(self):
        path, warnings = make_game.try_out(self.recipe(required=False), self.runner('crash2', None, 2), self.work)
        self.assertIsNone(path)
        self.assertTrue(warnings and 'Preview warning' in warnings[0])
        path, warnings = make_game.try_out(self.recipe(mode='warn'), self.runner('empty2', self.empty_png), self.work)
        self.assertIsNone(path)
        self.assertTrue(warnings and 'picture stayed empty' in warnings[0])
        no_picture = {'title': 'No Preview', 'picture': None}
        path, warnings = make_game.try_out(no_picture, self.runner('unused', self.ok_png), self.work)
        self.assertIsNone(path)
        self.assertTrue(warnings)

    def test_preview_timeout(self):
        runner = os.path.join(self.temp.name, 'slow')
        with open(runner, 'w') as f:
            f.write('#!/bin/sh\n/bin/sleep 2\n')
        os.chmod(runner, 0o755)
        with self.assertRaises(make_game.Problem) as caught:
            make_game.try_out(self.recipe(timeout=0.2), runner, self.work)
        self.assertIn('did not answer', caught.exception.detail)


class ToolAndStopTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.base = self.temp.name

    def tearDown(self):
        self.temp.cleanup()

    def script(self, path):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w') as f:
            f.write('#!/bin/sh\nexit 0\n')
        os.chmod(path, 0o755)
        return path

    def test_tools_can_be_bundled_located_or_missing_with_guidance(self):
        tool = self.script(os.path.join(self.base, 'my-sips'))
        clean = {k: v for k, v in os.environ.items() if not k.startswith('HOMEPORT_')}
        with mock.patch.dict(os.environ, clean, clear=True):
            os.environ['HOMEPORT_TOOL_SIPS'] = tool
            self.assertEqual(make_game.find_tool('sips'), tool)
            os.environ['HOMEPORT_TOOL_SIPS'] = os.path.join(self.base, 'missing')
            with self.assertRaises(make_game.Problem) as caught:
                make_game.find_tool('sips')
            self.assertEqual(str(caught.exception), 'Homeport cannot find sips.')
            self.assertTrue(caught.exception.mac)
            self.assertIn('HOMEPORT_TOOL_SIPS', caught.exception.detail)
        with mock.patch.dict(os.environ, clean, clear=True):
            tools = os.path.join(self.base, 'tools')
            os.makedirs(tools)
            cp = self.script(os.path.join(tools, 'cp'))
            os.environ['HOMEPORT_TOOLS'] = tools
            self.assertEqual(make_game.find_tool('cp'), cp)
        with mock.patch.dict(os.environ, clean, clear=True):
            fake_here = os.path.join(self.base, 'parts')
            os.makedirs(os.path.join(fake_here, 'tools'))
            bundled = self.script(os.path.join(fake_here, 'tools', 'codesign'))
            with mock.patch.object(make_game, 'HERE', fake_here):
                self.assertEqual(make_game.find_tool('codesign'), bundled)
        with mock.patch.dict(os.environ, clean, clear=True), \
                mock.patch.object(make_game, 'HERE', os.path.join(self.base, 'empty-parts')), \
                mock.patch.dict(make_game.TOOL_FALLBACKS, {'sips': []}):
            with self.assertRaises(make_game.Problem) as caught:
                make_game.find_tool('sips')
            self.assertIn('needs sips', str(caught.exception))
            self.assertTrue(caught.exception.mac)  # the window offers its Check my Mac page
            self.assertIn('comes with macOS', caught.exception.detail)
            self.assertIn('HOMEPORT_TOOLS', caught.exception.detail)
            self.assertIn('HOMEPORT_TOOL_SIPS', caught.exception.detail)

    def test_run_missing_command_is_clear(self):
        with self.assertRaises(make_game.Problem) as caught:
            make_game.run('/nonexistent/homeport-tool')
        self.assertIn('homeport-tool', str(caught.exception))
        self.assertIn('could not run', caught.exception.detail)

    def test_sigterm_stops_children_and_removes_the_temp_folder(self):
        work_dir = os.path.join(self.base, 'run')
        os.makedirs(work_dir)
        tmp = os.path.join(work_dir, 'tmp')
        os.makedirs(tmp)
        place = os.path.join(work_dir, 'copy')
        os.makedirs(place)
        exe = os.path.join(place, 'Game.exe')
        with open(exe, 'wb') as f:
            f.write(b'MZ' + b'\0' * 100)
        pidfile = os.path.join(work_dir, 'child.pid')
        out = os.path.join(work_dir, 'out')
        recipe = {'id': 'demo', 'title': 'Slow', 'program': {'path': 'Game.exe', 'sha256': make_game.digest(exe), 'version': '1'}}
        script_path = os.path.join(work_dir, 'driver.py')
        script = f'''
import os, sys
sys.path.insert(0, {APP!r})
import make_game
recipe = {recipe!r}
make_game.recipes = lambda: [recipe]
def fake_make_app(recipe, root, exe, work, anyway, support):
    make_game.run('/bin/sh', '-c', 'echo $$ > {pidfile}; exec /bin/sleep 30')
    raise SystemExit(99)
make_game.make_app = fake_make_app
sys.argv = ['make_game.py', 'make', {place!r}, {out!r}]
make_game.main()
'''
        with open(script_path, 'w') as f:
            f.write(script)
        env = dict(os.environ)
        env.update({'TMPDIR': tmp, 'HOMEPORT_PROCESS_GROUP': '1'})
        proc = subprocess.Popen([sys.executable, '-B', script_path], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, start_new_session=True)
        try:
            deadline = time.time() + 8
            while time.time() < deadline and not os.path.exists(pidfile):
                time.sleep(0.05)
            self.assertTrue(os.path.exists(pidfile), 'driver did not start its child')
            with open(pidfile) as f:
                for _ in range(50):
                    text = f.read().strip()
                    if text:
                        break
                    time.sleep(0.02)
                f.seek(0)
                child = int(f.read().strip())
            self.assertTrue(any(name.startswith('homeport-') for name in os.listdir(tmp)), 'no temporary folder while running')
            os.kill(proc.pid, signal.SIGTERM)
            output = proc.communicate(timeout=10)[0]
            self.assertEqual(proc.returncode, 2, output)
            alive = True
            for _ in range(50):
                try:
                    os.kill(child, 0)
                except ProcessLookupError:
                    alive = False
                    break
                time.sleep(0.05)
            self.assertFalse(alive, 'child process was left behind')
            self.assertEqual([n for n in os.listdir(tmp) if n.startswith('homeport-')], [])
        finally:
            if proc.poll() is None:
                os.killpg(proc.pid, signal.SIGKILL)
                proc.wait()


class RefreshTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.base = self.temp.name
        self.support = os.path.join(self.base, 'support')

    def tearDown(self):
        self.temp.cleanup()

    def write(self, root, name, text):
        path = os.path.join(root, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'w') as f:
            f.write(text)

    def read(self, root, name):
        with open(os.path.join(root, name)) as f:
            return f.read()

    def app(self, name, files):
        root = os.path.join(self.base, name)
        game = os.path.join(root, 'Contents/Resources/game')
        os.makedirs(game, exist_ok=True)
        for rel, text in files.items():
            self.write(game, rel, text)
        return root

    def test_refresh_updates_game_files_and_keeps_saves(self):
        old = self.app('Old.app', {'data/base.txt': 'v1', 'data/old.txt': 'old', 'data/world.sav': 'template'})
        new = self.app('New.app', {'data/base.txt': 'v2', 'data/fresh.txt': 'fresh', 'data/world.sav': 'template2'})
        place = os.path.join(self.support, 'demo', 'game')
        os.makedirs(place)
        for rel, text in {'data/base.txt': 'v1', 'data/old.txt': 'old', 'data/world.sav': 'PLAYER SAVE',
                          'data/new.sav': 'new save'}.items():
            self.write(place, rel, text)
        self.write(os.path.join(self.support, 'demo'), 'registry.txt', 'score')
        make_game.refresh_support(old, new, 'demo', self.support)
        self.assertEqual(self.read(place, 'data/base.txt'), 'v2')
        self.assertEqual(self.read(place, 'data/fresh.txt'), 'fresh')
        self.assertFalse(os.path.exists(os.path.join(place, 'data/old.txt')))
        self.assertEqual(self.read(place, 'data/world.sav'), 'PLAYER SAVE')
        self.assertEqual(self.read(place, 'data/new.sav'), 'new save')
        self.assertEqual(self.read(os.path.join(self.support, 'demo'), 'registry.txt'), 'score')
        recorded = make_game.read_manifest(os.path.join(self.support, 'demo', make_game.SUPPORT_MANIFEST))
        self.assertEqual(sorted(recorded), ['data/base.txt', 'data/fresh.txt', 'data/world.sav'])
        self.assertEqual(recorded['data/base.txt'], (2, digest_bytes(b'v2')))

    def test_manifest_round_trip_and_untrustworthy_manifests(self):
        app = self.app('Manifest.app', {'data/base.txt': 'v2', 'data/world.sav': 'template'})
        game = os.path.join(app, 'Contents/Resources/game')
        path = os.path.join(self.base, 'manifest.json')
        written = make_game.write_manifest(game, path)
        self.assertEqual(sorted(written['files']), ['data/base.txt', 'data/world.sav'])
        self.assertEqual(written['files']['data/base.txt'], {'size': 2, 'sha256': digest_bytes(b'v2')})
        self.assertEqual(make_game.read_manifest(path), {'data/base.txt': (2, digest_bytes(b'v2')), 'data/world.sav': (8, digest_bytes(b'template'))})
        self.assertIsNone(make_game.read_manifest(os.path.join(self.base, 'missing.json')))
        bad = [
            'not json',
            json.dumps({'format': 2, 'files': {}}),
            json.dumps({'format': 1, 'files': {'../escape': {'size': 1, 'sha256': '0' * 64}}}),
            json.dumps({'format': 1, 'files': {'/abs': {'size': 1, 'sha256': '0' * 64}}}),
            json.dumps({'format': 1, 'files': {'a.txt': {'size': 1, 'sha256': 'xyz'}}}),
            json.dumps({'format': 1, 'files': {'a.txt': {'size': -1, 'sha256': '0' * 64}}}),
            json.dumps({'format': 1, 'files': {'a.txt': {'size': 1, 'sha256': '0' * 64, 'extra': 1}}}),
        ]
        for index, text in enumerate(bad):
            with open(path, 'w') as f:
                f.write(text)
            self.assertIsNone(make_game.read_manifest(path), index)

    def test_refresh_without_old_app_uses_the_support_manifest(self):
        old = self.app('Old.app', {'data/base.txt': 'v1', 'data/old.txt': 'old', 'data/world.sav': 'template'})
        new = self.app('New.app', {'data/base.txt': 'v2', 'data/fresh.txt': 'fresh', 'data/world.sav': 'template2'})
        make_game.refresh_support(None, old, 'demo', self.support)  # first install records what the game shipped
        self.assertEqual([n for n in os.listdir(os.path.join(self.support, 'demo'))], [make_game.SUPPORT_MANIFEST])
        place = os.path.join(self.support, 'demo', 'game')
        for rel, text in {'data/base.txt': 'v1', 'data/old.txt': 'old', 'data/world.sav': 'PLAYER SAVE',
                          'data/new.sav': 'new save'}.items():
            self.write(place, rel, text)
        self.write(os.path.join(self.support, 'demo'), 'registry.txt', 'score')
        make_game.refresh_support(None, new, 'demo', self.support)  # the old app was deleted before re-making
        self.assertEqual(self.read(place, 'data/base.txt'), 'v2')
        self.assertEqual(self.read(place, 'data/fresh.txt'), 'fresh')
        self.assertFalse(os.path.exists(os.path.join(place, 'data/old.txt')))
        self.assertEqual(self.read(place, 'data/world.sav'), 'PLAYER SAVE')
        self.assertEqual(self.read(place, 'data/new.sav'), 'new save')
        self.assertEqual(self.read(os.path.join(self.support, 'demo'), 'registry.txt'), 'score')
        recorded = make_game.read_manifest(os.path.join(self.support, 'demo', make_game.SUPPORT_MANIFEST))
        self.assertEqual(sorted(recorded), ['data/base.txt', 'data/fresh.txt', 'data/world.sav'])
        self.assertEqual(recorded['data/base.txt'], (2, digest_bytes(b'v2')))

    def test_refresh_without_any_manifest_stays_conservative(self):
        new = self.app('New.app', {'data/base.txt': 'v2', 'data/fresh.txt': 'fresh', 'data/world.sav': 'template2'})
        place = os.path.join(self.support, 'demo', 'game')
        for rel, text in {'data/base.txt': 'v1', 'data/old.txt': 'old', 'data/world.sav': 'template'}.items():
            self.write(place, rel, text)
        make_game.refresh_support(None, new, 'demo', self.support)
        self.assertEqual(self.read(place, 'data/base.txt'), 'v1')       # differs from the new app: kept as a save
        self.assertEqual(self.read(place, 'data/old.txt'), 'old')       # absent from the new app: kept as a save
        self.assertEqual(self.read(place, 'data/world.sav'), 'template')
        self.assertEqual(self.read(place, 'data/fresh.txt'), 'fresh')

    def test_put_records_the_support_manifest_before_the_first_run(self):
        made = self.app('Demo.app', {'data/base.txt': 'v1'})
        game = os.path.join(made, 'Contents/Resources/game')
        make_game.write_manifest(game, os.path.join(made, 'Contents/Resources', make_game.MANIFEST))
        with open(os.path.join(made, 'Contents/Info.plist'), 'wb') as f:
            plistlib.dump({make_game.MARK: 'demo'}, f)
        folder = os.path.join(self.base, 'Apps')
        installed = make_game.put(made, folder, 'demo', self.support)
        self.assertTrue(os.path.isdir(installed))
        self.assertTrue(os.path.isfile(os.path.join(installed, 'Contents/Resources', make_game.MANIFEST)))
        recorded = make_game.read_manifest(os.path.join(self.support, 'demo', make_game.SUPPORT_MANIFEST))
        self.assertEqual(recorded, {'data/base.txt': (2, digest_bytes(b'v1'))})
        self.assertFalse(os.path.exists(os.path.join(self.support, 'demo', 'game')))

    def test_refresh_nothing_without_a_support_copy(self):
        old = self.app('Old.app', {'a.txt': 'old'})
        new = self.app('New.app', {'a.txt': 'new'})
        make_game.refresh_support(old, new, 'demo', self.support)
        self.assertFalse(os.path.exists(os.path.join(self.support, 'demo', 'game')))

    def test_put_refuses_a_foreign_app(self):
        folder = os.path.join(self.base, 'Apps')
        foreign = os.path.join(folder, 'Classic.app')
        os.makedirs(os.path.join(foreign, 'Contents'))
        with open(os.path.join(foreign, 'marker'), 'w') as f:
            f.write('not ours')
        made = self.app('Classic.app', {'a.txt': 'new'})
        with self.assertRaises(make_game.Problem) as caught:
            make_game.put(made, folder, 'demo', self.support)
        self.assertIn('already something else called Classic.app', str(caught.exception))
        self.assertEqual(self.read(foreign, 'marker'), 'not ours')

    def test_a_program_the_survey_fails_on_is_not_called_something_else(self):
        import check_game
        asked, make_game.capture = make_game.capture, lambda *a, **k: (1, 'Traceback', '')
        try:
            with tempfile.TemporaryDirectory() as folder:
                path = os.path.join(folder, 'game.exe')
                for data, title in ((b'MZ' + bytes(58) + b'\x40\0\0\0' + b'PE\0\0' + bytes(64), 'Homeport could not read this program'),
                                    (b'MZ' + bytes(100), 'It is not a Windows program'), (b'', 'It is not a Windows program')):
                    with open(path, 'wb') as f: f.write(data)
                    self.assertEqual(check_game.judge(make_game.findings(path))[1], title)
        finally:
            make_game.capture = asked


if __name__ == '__main__':
    unittest.main()
