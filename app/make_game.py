"""Makes a Mac app from a player's own copy of a Windows game on the list in games/.

    make_game.py make <folder, .zip or .exe> <folder for the app> [--game id]
    make_game.py check <anything>        what it is, and what a game that is not on the list would need

Runs on the player's Mac with only what is in this folder: nothing from Xcode or Homebrew. Prints one JSON
object a line: {"step", "done"} on the way, then {"app"}, {"checked"} or {"error", "detail"}."""
import argparse, concurrent.futures, fnmatch, hashlib, json, os, plistlib, shutil, signal, subprocess, sys, tempfile, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
MARK = 'MadeFromGame'
MOST_FILES, MOST_BYTES = 50000, 4 << 30
FLAGS = ('--no-default-config -target arm64-apple-macos13 -nostdlibinc -w -O3 -mcpu=apple-m1 -std=c11 -fsigned-char -ffp-contract=off '
         '-fno-strict-aliasing -fwrapv -fno-common -fshort-wchar').split()


class Problem(Exception):
    def __init__(self, text, detail=''):
        super().__init__(text)
        self.detail = detail


def say(**what):
    print(json.dumps(what, ensure_ascii=False), flush=True)


def recipes():
    folder = os.path.join(HERE, 'games')
    return [json.load(open(os.path.join(folder, n), encoding='utf-8')) for n in sorted(os.listdir(folder)) if n.endswith('.json')]


def digest(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for part in iter(lambda: f.read(1 << 20), b''):
            h.update(part)
    return h.hexdigest()


def run(*command, **options):
    """Only the given environment: nothing on the player's Mac may change the result."""
    done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace',
                          env={'PATH': '/usr/bin:/bin', 'LANG': 'en_US.UTF-8', 'TMPDIR': tempfile.gettempdir(), **options.pop('env', {})}, **options)
    if done.returncode:
        raise Problem('Something went wrong while making the app.', f'{os.path.basename(command[0])}: {done.stdout[-1500:]}')
    return done.stdout


def unpack(path, folder):
    try:
        with zipfile.ZipFile(path) as z:
            parts = z.infolist()
            if len(parts) > MOST_FILES or sum(p.file_size for p in parts) > MOST_BYTES:
                raise Problem('This .zip is too large to be one of these games.')
            z.extractall(folder)
    except (zipfile.BadZipFile, NotImplementedError, OSError):
        raise Problem('This .zip could not be opened. It may be damaged.')
    except RuntimeError:
        raise Problem('This .zip has a password.')
    return folder


def programs(place):
    if os.path.isfile(place):
        return [place]
    found, seen = [], 0
    for folder, folders, names in os.walk(place):
        folders.sort()
        seen += len(names)
        if seen > MOST_FILES:
            raise Problem('This folder has too much in it. Choose the folder of the game itself.')
        found += [os.path.join(folder, n) for n in sorted(names) if n.lower().endswith('.exe') and not n.startswith('._')]
    return found


def find_game(place, wanted):
    """The recipe and the game's own folder, by what the program is and not by its name."""
    found, known = programs(place), recipes()
    if not found:
        raise Problem('There is no Windows program (.exe) in there.')
    for path in found:
        if os.path.getsize(path) > 200 << 20:
            continue
        this = digest(path)
        for r in known:
            if r['program']['sha256'] == this and wanted in (None, r['id']):
                above = r['program']['path'].count('/') + 1
                root = os.path.abspath(path)
                for _ in range(above):
                    root = os.path.dirname(root)
                return r, root, path
    names = {os.path.basename(p).lower() for p in found}
    for r in known:
        if os.path.basename(r['program']['path']).lower() in names and wanted in (None, r['id']):
            raise Problem(f'This is another version of {r["title"]}.', f'The one that works: {r["program"]["version"]}.')
    if wanted:
        title = next(r['title'] for r in known if r['id'] == wanted)
        raise Problem(f'This is not {title}.', f'It holds {os.path.basename(found[0])}.')
    raise Problem('This game is not on the list yet.', os.path.basename(found[0]))


def copy_game(recipe, root, to):
    """The files the game reads. Names match without regard to case, as on Windows."""
    everything = []
    wanted = {p.split('/')[0].lower() for p in recipe['files'] if '/' in p}
    for top in sorted(os.listdir(root)):  # only the game's own: a lone .exe may lie among everything ever downloaded
        path = os.path.join(root, top)
        if not os.path.isdir(path):
            everything.append(top)
        elif top.lower() in wanted:
            for folder, folders, names in os.walk(path):
                folders.sort()
                everything += [os.path.relpath(os.path.join(folder, n), root) for n in names if n != '.DS_Store']
    for pattern in recipe['files']:
        wide = pattern.replace('**', '*').lower()
        depth = None if '**' in pattern else pattern.count('/')
        chosen = [f for f in everything if fnmatch.fnmatchcase(f.lower(), wide) and depth in (None, f.count('/'))]
        if not chosen and pattern not in recipe.get('may_lack', []):
            raise Problem('Some of the game\'s files are missing.', f'Nothing like {pattern} beside {os.path.basename(recipe["program"]["path"])}. '
                          'Choose the whole folder or .zip, not only the .exe.')
        for f in chosen:
            source, target = os.path.join(root, f), os.path.join(to, f)
            if os.path.islink(source):
                continue
            os.makedirs(os.path.dirname(target), exist_ok=True)
            shutil.copyfile(source, target)
    if recipe.get('start_in'):
        os.makedirs(os.path.join(to, recipe['start_in']), exist_ok=True)


def make_code(recipe, exe, work):
    """The game's own code as libgame.dylib."""
    code, objects = os.path.join(work, 'code'), os.path.join(work, 'objects')
    os.makedirs(objects)
    starts = [a for s in recipe.get('starts', []) for a in ('--start', s)]
    report = run(sys.executable, '-IB', os.path.join(HERE, 'convert_alone.py'), exe, code, *starts)
    say(step='Building it for this Mac', done=.35, report=report.strip())
    image = os.path.join(work, 'program.exe')
    shutil.copyfile(exe, image)
    with open(os.path.join(code, 'names.c'), 'w') as f:
        f.write('#include <stddef.h>\n'
                f'const char kit_program_name[] = {json.dumps(recipe["id"])};\n'
                f'const char kit_start_folder[] = {json.dumps(recipe.get("start_in", ""))};\n'
                '__asm__(".section __TEXT,__const\\n.globl _kit_program_resources\\n.p2align 4\\n_kit_program_resources:\\n"\n'
                '".incbin \\"program.exe\\"\\n_kit_program_resources_end:\\n.globl _kit_program_resources_size\\n.p2align 3\\n"\n'
                '"_kit_program_resources_size:\\n.quad _kit_program_resources_end - _kit_program_resources\\n.text\\n");\n')
    compiler = os.path.join(HERE, 'compiler')
    sources = sorted(n for n in os.listdir(code) if n.endswith('.c'))

    def build(name):
        run(os.path.join(compiler, 'bin/clang'), *FLAGS, '-resource-dir', os.path.join(compiler, 'clang'), '-I', os.path.join(HERE, 'convert'), '-I', code,
            '-c', os.path.join(code, name), '-o', os.path.join(objects, name[:-2] + '.o'), cwd=work)

    with concurrent.futures.ThreadPoolExecutor(max(1, (os.cpu_count() or 2) - 2)) as pool:
        for i, _ in enumerate(pool.map(build, sources)):
            say(step='Building it for this Mac', done=round(.35 + .4 * (i + 1) / len(sources), 3))
    library = os.path.join(work, 'libgame.dylib')
    run(os.path.join(compiler, 'bin/ld64.lld'), '-dylib', '-arch', 'arm64', '-platform_version', 'macos', '13.0', '13.0', '-undefined', 'dynamic_lookup',
        '-install_name', '@rpath/libgame.dylib', '-o', library, *(os.path.join(objects, n[:-2] + '.o') for n in sources))
    return library


def make_app(recipe, root, exe, work):
    contents = os.path.join(work, recipe['title'] + '.app', 'Contents')
    game = os.path.join(contents, 'Resources/game')
    for folder in ('MacOS', 'Frameworks', 'Resources/game'):
        os.makedirs(os.path.join(contents, folder))
    say(step='Copying the game', done=.05)
    copy_game(recipe, root, game)
    say(step='Reading the program', done=.1)
    library = make_code(recipe, exe, work)
    say(step='Putting the app together', done=.8)
    runner = os.path.join(contents, 'MacOS', recipe['id'])
    shutil.copy(os.path.join(HERE, 'runner'), runner)
    shutil.copy(library, os.path.join(contents, 'Frameworks'))
    for name in os.listdir(os.path.join(HERE, 'libraries')):
        shutil.copy(os.path.join(HERE, 'libraries', name), os.path.join(contents, 'Frameworks'))
    shutil.copytree(os.path.join(HERE, 'rr95data'), os.path.join(contents, 'Resources/rr95data'))
    shutil.copytree(os.path.join(HERE, 'licences'), os.path.join(contents, 'Resources/licences'))
    info = {'CFBundleName': recipe['title'], 'CFBundleDisplayName': recipe['title'], 'CFBundleExecutable': recipe['id'],
            'CFBundleIdentifier': f'local.homeport.{recipe["id"]}', 'CFBundlePackageType': 'APPL', 'CFBundleShortVersionString': '1.0',
            'CFBundleVersion': '1', 'CFBundleInfoDictionaryVersion': '6.0', 'LSMinimumSystemVersion': '13.0', 'NSHighResolutionCapable': True,
            'LSApplicationCategoryType': 'public.app-category.games', MARK: recipe['id'], 'HomeportSettings': 1}
    icon = make_icon(exe, work)
    if icon:
        shutil.copy(icon, os.path.join(contents, 'Resources/game.icns'))
        info['CFBundleIconFile'] = 'game'
    with open(os.path.join(contents, 'Info.plist'), 'wb') as f:
        plistlib.dump(info, f)
    app = os.path.dirname(contents)
    sign(contents, app)
    say(step='Trying it out', done=.9)
    picture = try_out(recipe, runner, work)
    shutil.copy(picture, os.path.join(contents, 'Resources/picture.png'))
    sign(contents, app)
    run('/usr/bin/codesign', '--verify', '--deep', '--strict', app)
    return app


def sign(contents, app):
    """For this Mac only."""
    libraries = os.path.join(contents, 'Frameworks')
    run('/usr/bin/codesign', '--force', '--sign', '-', *(os.path.join(libraries, n) for n in sorted(os.listdir(libraries))))
    run('/usr/bin/codesign', '--force', '--sign', '-', app)


def make_icon(exe, work):
    """The program's largest icon. An app without one still works."""
    try:
        ico, icns = os.path.join(work, 'game.ico'), os.path.join(work, 'game.icns')
        run(sys.executable, '-IB', os.path.join(HERE, 'convert_alone.py'), '--icon', exe, ico)
        run(os.path.join(HERE, 'icon'), ico, icns)
        return icns
    except Problem:
        return None


def try_out(recipe, runner, work):
    """Runs the game out of sight, with a home folder of its own, and takes a picture of it."""
    home, picture = os.path.join(work, 'home'), os.path.join(work, 'picture.png')
    os.makedirs(os.path.join(home, 'Library/Application Support'))
    at = recipe['picture']['at']
    command = [runner, '--clock', 'virtual', *recipe['picture']['options'], '--shot', f'{at}:{picture}', '--quit', str(at + 500)]
    failed = f'{recipe["title"]} was built but did not start properly.'
    wait = recipe['picture'].get('timeout', 60)
    try:
        done = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', timeout=wait,
                              env={'HOME': home, 'PATH': '/usr/bin:/bin', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy'})
    except subprocess.TimeoutExpired:
        raise Problem(failed, f'It did not answer in {wait} seconds.')
    if done.returncode not in recipe['exit_codes'] or not os.path.exists(picture):
        raise Problem(failed, f'exit {done.returncode}: {done.stdout[-1500:]}')
    plain = os.path.join(work, 'picture.bmp')
    run('/usr/bin/sips', '-s', 'format', 'bmp', picture, '--out', plain)
    data = open(plain, 'rb').read()
    start = int.from_bytes(data[10:14], 'little')
    size = int.from_bytes(data[28:30], 'little') // 8
    if len({data[i:i + 3] for i in range(start, len(data) - 3, size * 7)}) < 3:
        raise Problem(failed, 'Its picture stayed empty.')
    return picture


def put(app, folder):
    """The finished app takes its place in one step; an older one made here is replaced."""
    os.makedirs(folder, exist_ok=True)
    target = os.path.join(folder, os.path.basename(app))
    if os.path.lexists(target):
        try:
            with open(os.path.join(target, 'Contents/Info.plist'), 'rb') as f:
                ours = MARK in plistlib.load(f)
        except (OSError, plistlib.InvalidFileException):
            ours = False
        if not ours:
            raise Problem(f'There is already something else called {os.path.basename(app)} in {folder}.', 'Move or rename it, then try again.')
    waiting = tempfile.mkdtemp(prefix='.making-', dir=folder)
    try:
        run('/bin/cp', '-cR', app, waiting)
        if os.path.lexists(target):
            os.rename(target, os.path.join(waiting, 'old'))
        os.rename(os.path.join(waiting, os.path.basename(app)), target)
    finally:
        shutil.rmtree(waiting, ignore_errors=True)
    return target


def make(place, folder, wanted):
    if not os.path.exists(place):
        raise Problem('That file is no longer there.')
    with tempfile.TemporaryDirectory(prefix='homeport-') as work:
        work = os.path.realpath(work)
        say(step='Looking at your copy', done=.02)
        if os.path.isfile(place) and zipfile.is_zipfile(place) and not place.lower().endswith('.exe'):
            place = unpack(place, os.path.join(work, 'copy'))
        elif os.path.isfile(place) and not place.lower().endswith('.exe'):
            raise Problem('Choose the game\'s folder, its .zip or its .exe.')
        recipe, root, exe = find_game(place, wanted)
        say(game=recipe['id'])
        say(app=put(make_app(recipe, root, exe, work), folder), game=recipe['id'])


def findings(path):
    out = subprocess.run([sys.executable, '-IB', os.path.join(HERE, 'convert_alone.py'), '--survey', path], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                         text=True, env={'PATH': '/usr/bin:/bin'})
    try:
        return json.loads(out.stdout)[0]['found']
    except (ValueError, IndexError):
        return [{'kind': 'processor', 'what': 'not a Windows program', 'state': 'missing', 'more': 'This file cannot be read as one.'}]


def listed(path):
    known, name, this = recipes(), os.path.basename(path).lower(), digest(path)
    for r in known:
        if r['program']['sha256'] == this:
            return r['id'], r['title'], True
    for r in known:
        if os.path.basename(r['program']['path']).lower() == name:
            return r['id'], r['title'], False
    return None


def check(place):
    if not os.path.exists(place):
        raise Problem('That file is no longer there.')
    sys.path.insert(0, HERE)
    import check_game
    with tempfile.TemporaryDirectory(prefix='homeport-') as work:
        try:
            say(checked=check_game.examine(place, os.path.realpath(work), findings, listed))
        except (zipfile.BadZipFile, NotImplementedError):
            raise Problem('This .zip could not be opened. It may be damaged.')
        except RuntimeError:
            raise Problem('This .zip has a password.')


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='what', required=True)
    m = sub.add_parser('make')
    m.add_argument('place')
    m.add_argument('folder')
    m.add_argument('--game')
    sub.add_parser('check').add_argument('place')
    a = ap.parse_args()
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(2))  # stopped by the player: leave nothing behind
    try:
        make(a.place, os.path.abspath(a.folder), a.game) if a.what == 'make' else check(a.place)
    except Problem as p:
        say(error=str(p), detail=p.detail)
        sys.exit(1)
    except OSError as e:
        full = e.errno == 28
        say(error='The disk is full.' if full else 'A file could not be read or written.', detail=str(e))
        sys.exit(1)


if __name__ == '__main__':
    main()
