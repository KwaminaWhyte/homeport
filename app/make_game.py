"""Makes a Mac app from a player's own copy of a Windows game on the list in games/.

    make_game.py make <folder, .zip or .exe> <folder for the app> [--game id] [--support folder] [--anyway]
    make_game.py check <anything>        what it is, and what a game that is not on the list would need
    make_game.py peel <repack, installer or disc image> <new folder> [--note <text file with its password>]

Runs on the player's Mac with only what is in this folder: nothing from Xcode or Homebrew. Prints one JSON
object a line: {"step", "done"} on the way, then {"app"}, {"checked"}, {"loose"} or {"error", "detail"}. A game that
is still inside archives and installers is unpacked by peel.py first; {"peeled"} says which.

The recipe schema is described in app/README.md. Every recipe in games/ is checked before it is used; a broken
one is reported, never ignored."""
import argparse, fnmatch, hashlib, importlib, json, os, plistlib, re, shutil, signal, subprocess, sys, tempfile, threading, time, zipfile
from urllib.parse import urlparse

HERE = os.path.dirname(os.path.abspath(__file__))
MARK = 'MadeFromGame'
MANIFEST = 'game-manifest.json'             # in Contents/Resources beside game/
SUPPORT_MANIFEST = '.homeport-game.json'    # beside Application Support/<id>/game
MOST_FILES, MOST_BYTES = 100000, 64 << 30    # as peel.py has for one layer
RECIPE_PROBLEMS = []
ACTIVE = set()
STOPPING = False
REFUSED = 3             # what convert_alone.py ends with when it has said why a program cannot be converted


class Problem(Exception):
    """mac: this Mac lacks something, and the window has a page for that. anyway: the player may choose to try all the same."""
    def __init__(self, text, detail='', show_report=False, mac=False, anyway=False):
        super().__init__(text)
        self.detail, self.show_report, self.mac, self.anyway = detail, show_report, mac, anyway


def say(**what):
    print(json.dumps(what, ensure_ascii=False), flush=True)


# -- The game list and its schema ---------------------------------------------------------------

RECIPE_KEYS = {'id', 'title', 'maker', 'year', 'about', 'known', 'tint', 'program', 'programs', 'files', 'may_lack',
               'start_in', 'higher_level_device', 'starts', 'args', 'modules', 'download', 'keys', 'picture', 'exit_codes'}
PROGRAM_KEYS = {'path', 'sha256', 'version'}
DOWNLOAD_KEYS = {'url', 'size', 'site', 'sha256'}
PICTURE_KEYS = {'at', 'options', 'timeout', 'required', 'mode'}


def relative_pattern(value, glob=True):
    """A safe path or pattern inside the game's own folder: no absolute path, no .. and POSIX separators."""
    if not isinstance(value, str) or not value or '\0' in value or '\\' in value or value.startswith('/'):
        return False
    parts = value.split('/')
    if any(part in ('', '.', '..') for part in parts):
        return False
    if not glob and any(c in value for c in '*?['):
        return False
    return True


def sha_problem(value, where):
    return [] if isinstance(value, str) and re.fullmatch(r'[0-9a-f]{64}', value) else [f'{where} must be 64 lowercase hex digits']


def validate_recipe(recipe):
    """Every problem with one recipe object. Empty means it is valid."""
    if not isinstance(recipe, dict):
        return ['recipe must be a JSON object']
    errors = []
    unknown = sorted(set(recipe) - RECIPE_KEYS)
    if unknown:
        errors.append(f'unknown field{"s" if len(unknown) > 1 else ""}: {", ".join(unknown)}')
    for key in ('id', 'title', 'maker', 'about', 'known'):
        value = recipe.get(key)
        if not isinstance(value, str) or (key != 'known' and not value.strip()):
            errors.append(f'{key} must be a non-empty string' if key != 'known' else 'known must be a string')
    if isinstance(recipe.get('id'), str) and not re.fullmatch(r'[a-z0-9][a-z0-9_-]*', recipe['id']):
        errors.append('id must use lowercase letters, digits, - and _')
    year = recipe.get('year')
    if not isinstance(year, int) or isinstance(year, bool) or not 1970 <= year <= 2100:
        errors.append('year must be a year between 1970 and 2100')
    tint = recipe.get('tint')
    if tint is not None and not (isinstance(tint, str) and re.fullmatch(r'[0-9A-Fa-f]{6}', tint)):
        errors.append('tint must be 6 hex digits')
    program = recipe.get('program')
    if not isinstance(program, dict):
        errors.append('program must be an object')
    else:
        extra = sorted(set(program) - PROGRAM_KEYS)
        if extra:
            errors.append(f'unknown program field{"s" if len(extra) > 1 else ""}: {", ".join(extra)}')
        if not relative_pattern(program.get('path'), glob=False):
            errors.append('program.path must be a relative path inside the game')
        if not isinstance(program.get('version'), str) or not program['version'].strip():
            errors.append('program.version must be a non-empty string')
        errors += sha_problem(program.get('sha256'), 'program.sha256')
    first = program.get('path') if isinstance(program, dict) else ''
    errors += beside_module('more_programs').problems(recipe.get('programs'), first, lambda path: relative_pattern(path, glob=False))
    files = recipe.get('files', [])
    if not isinstance(files, list) or not all(relative_pattern(p) for p in files):
        errors.append('files must be a list of relative file or folder patterns')
    may_lack = recipe.get('may_lack', [])
    if not isinstance(may_lack, list) or not all(relative_pattern(p) for p in may_lack):
        errors.append('may_lack must be a list of relative file patterns')
    start_in = recipe.get('start_in')
    if start_in is not None and not relative_pattern(start_in, glob=False):
        errors.append('start_in must be a relative folder inside the game')
    if not isinstance(recipe.get('higher_level_device', False), bool): errors.append('higher_level_device must be true or false')
    starts = recipe.get('starts', [])
    if not isinstance(starts, list) or not all(isinstance(s, str) and re.fullmatch(r'0x[0-9a-fA-F]+', s) for s in starts):
        errors.append('starts must be a list of hex addresses like 0x401000')
    args = recipe.get('args', [])
    if not isinstance(args, list) or not all(isinstance(a, str) and a and '\0' not in a for a in args):
        errors.append('args must be a list of non-empty strings')
    modules = recipe.get('modules', [])
    if not isinstance(modules, list) or not all(relative_pattern(p) for p in modules):
        errors.append('modules must be a list of relative DLL path patterns')
    keys = recipe.get('keys')
    if not isinstance(keys, list) or any(not isinstance(k, list) or len(k) != 2 or not all(isinstance(x, str) for x in k) for k in keys):
        errors.append('keys must be a list of [keys, action] pairs of strings')
    download = recipe.get('download')
    if download is not None:
        if not isinstance(download, dict):
            errors.append('download must be an object or null')
        else:
            extra = sorted(set(download) - DOWNLOAD_KEYS)
            if extra:
                errors.append(f'unknown download field{"s" if len(extra) > 1 else ""}: {", ".join(extra)}')
            url = download.get('url')
            parsed = urlparse(url) if isinstance(url, str) else None
            if not parsed or parsed.scheme not in ('http', 'https') or not parsed.netloc:
                errors.append('download.url must be an http or https URL')
            if not isinstance(download.get('site'), str) or not download['site'].strip():
                errors.append('download.site must be a non-empty string')
            if not isinstance(download.get('size'), str):
                errors.append('download.size must be a string (it may be empty)')
            if download.get('sha256') is not None:
                errors += sha_problem(download['sha256'], 'download.sha256')
    picture = recipe.get('picture')
    exit_codes = recipe.get('exit_codes')
    if picture is not None:
        if not isinstance(picture, dict):
            errors.append('picture must be an object or null')
        else:
            extra = sorted(set(picture) - PICTURE_KEYS)
            if extra:
                errors.append(f'unknown picture field{"s" if len(extra) > 1 else ""}: {", ".join(extra)}')
            at = picture.get('at')
            if not isinstance(at, int) or isinstance(at, bool) or at < 0:
                errors.append('picture.at must be a non-negative whole number of milliseconds')
            options = picture.get('options', [])
            if not isinstance(options, list) or not all(isinstance(o, str) for o in options):
                errors.append('picture.options must be a list of strings')
            elif any(o == '--answer' and '=' not in ''.join(options[n + 1:n + 2]) for n, o in enumerate(options)):
                errors.append('picture.options: --answer needs the title of the box, <ms>:<title>=<button>')
            timeout = picture.get('timeout')
            if timeout is not None and (isinstance(timeout, bool) or not isinstance(timeout, (int, float)) or timeout <= 0):
                errors.append('picture.timeout must be a positive number of seconds')
            if 'required' in picture and not isinstance(picture['required'], bool):
                errors.append('picture.required must be true or false')
            if 'mode' in picture and picture['mode'] not in ('required', 'warn'):
                errors.append('picture.mode must be "required" or "warn"')
            if not isinstance(exit_codes, list) or not all(isinstance(c, int) and not isinstance(c, bool) for c in exit_codes):
                errors.append('exit_codes must be a list of integers when a preview is set')
    elif exit_codes is not None and (not isinstance(exit_codes, list) or not all(isinstance(c, int) and not isinstance(c, bool) for c in exit_codes)):
        errors.append('exit_codes must be a list of integers')
    return errors


def load_recipes(folder=None):
    """(valid recipes, problems) from a games folder. Nothing invalid is silently accepted."""
    folder = folder or os.path.join(HERE, 'games')
    valid, problems, seen = [], [], {}
    try:
        names = sorted(n for n in os.listdir(folder) if n.endswith('.json'))
    except OSError as error:
        return [], [f'{folder}: {error}']
    for name in names:
        try:
            with open(os.path.join(folder, name), encoding='utf-8') as f:
                recipe = json.load(f)
        except (OSError, ValueError) as error:
            problems.append(f'{name}: cannot be read: {error}')
            continue
        errors = validate_recipe(recipe)
        if errors:
            problems.append(f'{name}: {"; ".join(errors)}')
            continue
        if recipe['id'] in seen:
            problems.append(f'{name}: id "{recipe["id"]}" is also used by {seen[recipe["id"]]}')
            continue
        seen[recipe['id']] = name
        valid.append(recipe)
    return valid, problems


def recipes():
    valid, problems = load_recipes()
    RECIPE_PROBLEMS[:] = problems
    return valid


# -- Tools and processes -----------------------------------------------------------------------

# Only these tools are called from outside Homeport's own parts. They may be bundled with Homeport, put in the
# player's HOMEPORT_TOOLS folders, named by HOMEPORT_TOOL_<NAME>, or found in the standard macOS places.
TOOL_FALLBACKS = {
    'codesign': ['/usr/bin/codesign'],
    'sips': ['/usr/bin/sips'],
    'cp': ['/bin/cp'],
}
TOOL_GUIDANCE = {
    'codesign': 'It comes with macOS; if it is missing, update macOS or set HOMEPORT_TOOL_CODESIGN to its full path.',
    'sips': 'It comes with macOS; if it is missing, restore it or set HOMEPORT_TOOL_SIPS to its full path.',
    'cp': 'It comes with macOS; if it is missing, restore it or set HOMEPORT_TOOL_CP to its full path.',
}


def executable(path):
    return os.path.isfile(path) and os.access(path, os.X_OK)


def find_tool(name):
    """A needed tool, looked up explicitly; never by the player's whole PATH."""
    for variable in ('HOMEPORT_TOOL_' + name.upper(), 'HOMEPORT_' + name.upper()):
        explicit = os.environ.get(variable)
        if explicit:
            if executable(explicit):
                return explicit
            raise Problem(f'Homeport cannot find {name}.', f'{variable} is set to {explicit}, which is not a program. {TOOL_GUIDANCE[name]}', mac=True)
    folders = [p for p in os.environ.get('HOMEPORT_TOOLS', '').split(os.pathsep) if p]
    folders += [os.path.join(HERE, 'tools'), os.path.join(HERE, 'bin')]
    for folder in folders:
        candidate = os.path.join(folder, name)
        if executable(candidate):
            return candidate
    for candidate in TOOL_FALLBACKS.get(name, []):
        if executable(candidate):
            return candidate
    raise Problem(f'Homeport needs {name} to make the app, and it is not on this Mac.',
                  f'{TOOL_GUIDANCE.get(name, "")} Homeport also looks in its own tools folder, the folders in HOMEPORT_TOOLS, '
                  f'and HOMEPORT_TOOL_{name.upper()}.'.strip(), mac=True)


def bundled(*parts):
    path = os.path.join(HERE, *parts)
    if not executable(path):
        raise Problem('Homeport is incomplete.', f'Its own {os.path.basename(path)} is missing. Get Homeport again.', mac=True)
    return path


def child_environment(extra=None):
    """Only the given environment: nothing on the player's Mac may change the result."""
    env = {'PATH': '/usr/bin:/bin', 'LANG': 'en_US.UTF-8', 'TMPDIR': tempfile.gettempdir()}
    if extra:
        env.update(extra)
    return env


def terminate_children(kill=False):
    for proc in list(ACTIVE):
        try:
            if proc.poll() is None:
                (proc.kill if kill else proc.terminate)()
        except OSError:
            pass


def request_stop(*_):
    """SIGTERM or SIGINT: stop our children and unwind, so temporary folders are removed."""
    global STOPPING
    STOPPING = True
    terminate_children()
    threading.Thread(target=lambda: (time.sleep(0.5), terminate_children(True)), daemon=True).start()
    raise SystemExit(2)


def _reap(proc):
    if proc.poll() is None:
        proc.terminate()
        try:
            proc.wait(timeout=1)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()


def run(*command, **options):
    env, refused = child_environment(options.pop('env', None)), options.pop('refused', None)
    try:
        proc = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', env=env, **options)
    except (FileNotFoundError, PermissionError) as error:
        name = os.path.basename(command[0])
        raise Problem(f'{name} is missing.', f'Homeport could not run {command[0]}: {error}', mac=True)
    ACTIVE.add(proc)
    try:
        out, _ = proc.communicate()
    except BaseException:
        _reap(proc)
        raise
    finally:
        ACTIVE.discard(proc)
    if proc.returncode:
        if refused is not None and proc.returncode == refused:
            raise Problem(*beside_module('reasons').not_convertible(out))
        if 'No space left on device' in out:
            raise OSError(28, 'No space left on device')
        raise Problem('Something went wrong while making the app.', f'{os.path.basename(command[0])}: {out[-1500:]}')
    return out


def end_group(proc):
    """The program and what it started and left behind."""
    try:
        os.killpg(proc.pid, signal.SIGKILL)
    except OSError:
        pass


def capture(command, env, timeout):
    """Run a program, with a time limit. Returns (exit code or None on timeout, output, timed out). Those that it started end with it."""
    try:
        proc = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors='replace', env=env, start_new_session=True)
    except (FileNotFoundError, PermissionError) as error:
        raise Problem('Homeport could not start the game.', f'{command[0]}: {error}')
    ACTIVE.add(proc)
    try:
        try:
            out, _ = proc.communicate(timeout=timeout)
        except subprocess.TimeoutExpired:
            end_group(proc)
            out, _ = proc.communicate()
            return None, out, True
    except BaseException:
        _reap(proc)
        raise
    finally:
        ACTIVE.discard(proc)
        end_group(proc)
    return proc.returncode, out, False


# -- Looking at a copy -------------------------------------------------------------------------

def digest(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for part in iter(lambda: f.read(1 << 20), b''):
            h.update(part)
    return h.hexdigest()


def tree_files(root):
    """Relative paths of the regular files under root, in a stable order."""
    found = []
    for folder, folders, names in os.walk(root):
        folders.sort()
        for name in sorted(names):
            if name == '.DS_Store':
                continue
            path = os.path.join(folder, name)
            if os.path.isfile(path) and not os.path.islink(path):
                found.append(os.path.relpath(path, root).replace(os.sep, '/'))
    return found


def safe_relative(rel):
    """A relative path that stays inside the game folder."""
    if not isinstance(rel, str) or not rel or '\0' in rel or '\\' in rel or rel.startswith('/'):
        return False
    return all(part not in ('', '.', '..') for part in rel.split('/'))


def make_manifest(folder):
    """Relative path -> size and SHA-256 of every original file in a game folder."""
    files = {}
    for rel in tree_files(folder):
        path = os.path.join(folder, rel)
        try:
            files[rel] = {'size': os.path.getsize(path), 'sha256': digest(path)}
        except OSError:
            continue
    return {'format': 1, 'files': files}


def write_manifest(folder, path):
    """Record a game folder's original files, atomically."""
    data = make_manifest(folder)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    temporary = path + '.tmp'
    with open(temporary, 'w', encoding='utf-8') as f:
        json.dump(data, f, indent=1, sort_keys=True)
        f.write('\n')
    os.replace(temporary, path)
    return data


def read_manifest(path):
    """{relative path: (size, sha256)} from a manifest, or None when it is missing or not trustworthy."""
    try:
        with open(path, encoding='utf-8') as f:
            data = json.load(f)
    except (OSError, ValueError):
        return None
    if not isinstance(data, dict) or data.get('format') != 1 or not isinstance(data.get('files'), dict):
        return None
    files = {}
    for rel, info in data['files'].items():
        if not safe_relative(rel) or not isinstance(info, dict) or set(info) != {'size', 'sha256'}:
            return None
        size, sha = info.get('size'), info.get('sha256')
        if isinstance(size, bool) or not isinstance(size, int) or size < 0:
            return None
        if not isinstance(sha, str) or not re.fullmatch(r'[0-9a-f]{64}', sha):
            return None
        files[rel] = (size, sha)
    return files


def support_manifest_path(recipe_id, support):
    return os.path.join(support, recipe_id, SUPPORT_MANIFEST)


def save_support_manifest(recipe_id, support, game):
    """Remember the game's originals beside the player's copy, so a later re-make can tell them from saves
    even if the old app was deleted."""
    if not os.path.isdir(game):
        return
    try:
        write_manifest(game, support_manifest_path(recipe_id, support))
    except OSError:
        pass


def unpack(path, folder):
    try:
        with zipfile.ZipFile(path) as z:
            parts = z.infolist()
            if len(parts) > MOST_FILES or sum(p.file_size for p in parts) > MOST_BYTES:
                raise Problem('This .zip is too large to be one of these games.')
            beside_module('room').need(sum(p.file_size for p in parts), os.path.dirname(folder), os.path.basename(path), Problem)
            z.extractall(folder)
    except (zipfile.BadZipFile, NotImplementedError, OSError) as error:
        if getattr(error, 'errno', None) == 28:
            raise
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


def beside_module(name):
    if HERE not in sys.path:
        sys.path.insert(0, HERE)
    return importlib.import_module(name)


def check_game_module():
    return beside_module('check_game')



def unpack_layers(place, name, work, wanted=None, kind=None, note=None, kept=None):
    """The loose game out of a repack, an installer or a disc image. Nothing in there is run. `kept`: a room.Kept, where it may be already."""
    if kept and (there := kept.find(place)):
        say(step='Taking what was unpacked last time', peeled=there[1])
        return there[0]
    peel = beside_module('peel')
    folder = os.path.join(work, 'layers')
    os.makedirs(folder)
    peeler = peel.Peeler(folder, say, note, active=ACTIVE)
    try:
        loose = peeler.peel(place)
    except peel.Stop as stop:
        report = None if wanted else examine_copy(place, name, work, kind)
        if report:
            stop.explain(report, peeler.trail)
            say(checked=report)
        raise Problem(str(stop), ' '.join([stop.detail, *peeler.trail]).strip())
    say(peeled=peeler.trail)
    if kept:
        kept.fresh = place, loose, peeler.trail
    return loose


def ranked_programs(place):
    """Found programs in the order a player would mean them: the game, not its helpers."""
    found = programs(place)
    base = place if os.path.isdir(place) else os.path.dirname(os.path.abspath(place))
    cg = check_game_module()
    ranked = []
    for path in found:
        rel = os.path.relpath(path, base).replace(os.sep, '/') if os.path.isdir(place) else os.path.basename(path)
        try:
            size = os.path.getsize(path)
        except OSError:
            size = 0
        ranked.append((cg.rank(rel, size), rel, size, path))
    order = {rel: i for i, (rel, _) in enumerate(cg.in_order((item[1], item[2]) for item in ranked))}
    return sorted(ranked, key=lambda item: order[item[1]])


def find_game(place, wanted):
    """The recipe and the game's own folder, by what the program is and not by its name."""
    ranked, known = ranked_programs(place), recipes()
    if not ranked:
        raise Problem('There is no Windows program (.exe) in there.')
    for _, rel, size, path in ranked:
        if size > check_game_module().LARGEST:
            continue
        this = digest(path)
        for r in known:
            if r['program']['sha256'] == this and wanted in (None, r['id']):
                above = r['program']['path'].count('/') + 1
                root = os.path.abspath(path)
                for _ in range(above):
                    root = os.path.dirname(root)
                return r, root, path
    names = {os.path.basename(path).lower() for _, _, _, path in ranked}
    for r in known:
        if os.path.basename(r['program']['path']).lower() in names and wanted in (None, r['id']):
            matching = [rel for _, rel, _, path in ranked if os.path.basename(path).lower() == os.path.basename(r['program']['path']).lower()]
            raise Problem(f'This is another version of {r["title"]}.', f'The one that works: {r["program"]["version"]}. It holds {matching[0]}.', show_report=True)
    if wanted:
        title = next((r['title'] for r in known if r['id'] == wanted), wanted)
        raise Problem(f'This is not {title}.', f'It holds {ranked[0][1]}.')
    plausible = [item for item in ranked if not (item[0][0] or item[0][1])] or ranked
    shown = [item[1] for item in plausible[:5]]
    detail = 'It holds ' + ', '.join(shown)
    if len(plausible) > len(shown):
        detail += f' and {len(plausible) - len(shown)} more'
    raise Problem('This game is not on the list yet.', detail + '.', show_report=True)


def findings(path):
    try:
        _, out, _ = capture([sys.executable, '-IB', os.path.join(HERE, 'convert_alone.py'), '--survey', path], child_environment(), None)
    except Problem:
        out = ''
    try:
        return json.loads(out)[0]['found']
    except (ValueError, IndexError):
        with open(path, 'rb') as f:
            start = f.read(4096)
        at = int.from_bytes(start[60:64], 'little')
        if start[:2] == b'MZ' and start[at:at + 4] == b'PE\0\0':  # it is one: the fault is Homeport's
            return [{'kind': 'processor', 'what': 'unread', 'state': 'missing', 'more': 'Check it again. If it stays so, copy the report and open an issue on Homeport\'s GitHub page.'}]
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


def examine_copy(place, name, work, kind=None):
    """check_game's report, made while the unpacked copy still exists."""
    cg = check_game_module()
    look = os.path.join(work, 'look')
    os.makedirs(look, exist_ok=True)
    try:
        report = cg.examine(place, look, findings, listed)
    except OSError:
        return None
    report['name'] = name
    if kind:
        report['kind'] = kind
    return report


def refresh_support(old_app, new_app, recipe_id, support):
    """Bring Application Support/<id>/game up to the new app's files, keeping every save.
    Originals come from the old app (its manifest or its game folder), or from the support manifest written at make
    time when the old app is gone. Apps without a manifest stay conservative: differing or extra files are saves."""
    place = os.path.join(support, recipe_id, 'game')
    new_game = os.path.join(new_app, 'Contents/Resources/game')
    old_game = os.path.join(old_app, 'Contents/Resources/game') if old_app and os.path.isdir(old_app) else None
    if old_game and not os.path.isdir(old_game):
        old_game = None
    if not os.path.isdir(place):
        save_support_manifest(recipe_id, support, new_game)
        return

    def same(a, b):
        try:
            if os.path.getsize(a) != os.path.getsize(b):
                return False
            with open(a, 'rb') as fa, open(b, 'rb') as fb:
                while True:
                    pa, pb = fa.read(1 << 20), fb.read(1 << 20)
                    if pa != pb:
                        return False
                    if not pa:
                        return True
        except OSError:
            return False

    old_known = None
    if old_game:
        old_known = read_manifest(os.path.join(old_app, 'Contents/Resources', MANIFEST))
        if old_known is None:
            old_known = {rel: (info['size'], info['sha256']) for rel, info in make_manifest(old_game)['files'].items()}
    else:
        old_known = read_manifest(support_manifest_path(recipe_id, support))
    new_files = tree_files(new_game) if os.path.isdir(new_game) else []
    new_set = set(new_files)
    saves = set()
    current_files = tree_files(place)
    if old_known is not None:
        for rel in current_files:
            path, info = os.path.join(place, rel), old_known.get(rel)
            if info is None:
                saves.add(rel)
                continue
            try:
                if os.path.getsize(path) != info[0] or digest(path) != info[1]:
                    saves.add(rel)
            except OSError:
                saves.add(rel)
    else:
        for rel in current_files:
            target = os.path.join(new_game, rel)
            if not os.path.isfile(target) or not same(os.path.join(place, rel), target):
                saves.add(rel)
    for rel in current_files:
        if rel in saves or rel in new_set:
            continue
        try:
            os.remove(os.path.join(place, rel))
        except OSError:
            pass
    for folder, dirs, names in os.walk(place, topdown=False):
        if folder != place:
            try:
                os.rmdir(folder)
            except OSError:
                pass
    for rel in new_files:
        if rel in saves:
            continue
        source, target = os.path.join(new_game, rel), os.path.join(place, rel)
        if os.path.isfile(target) and same(source, target):
            continue
        os.makedirs(os.path.dirname(target), exist_ok=True)
        if os.path.lexists(target):
            os.remove(target)
        beside_module('room').copy_file(source, target)
    save_support_manifest(recipe_id, support, new_game)


# -- Copying and building ----------------------------------------------------------------------

def copy_game(recipe, root, to):
    return beside_module('recipe_files').copy_game(recipe, root, to, Problem)


def make_code(recipe, exe, work, modules=(), look=None, without=(), name='libgame.dylib'):
    """The game's own code as a library, called `name`. `look` is where DLLs may lie that the program loads by name."""
    builder, code, objects = beside_module('build_code'), os.path.join(work, 'code'), os.path.join(work, 'objects')
    shutil.rmtree(objects, ignore_errors=True)
    os.makedirs(objects)
    starts = [a for s in recipe.get('starts', []) for a in ('--start', s)]
    module_args = [a for m in modules for a in ('--module', m)] + (['--look', look] if look else []) + [a for n in without for a in ('--without', n)]
    report = run(sys.executable, '-IB', os.path.join(HERE, 'convert_alone.py'), exe, code, *recipe.get('args', []), *module_args, *starts, refused=REFUSED)
    report = report.strip()
    log = code + '.log'
    untranslated = []
    if os.path.isfile(log):
        with open(log, encoding='utf-8', errors='replace') as f:
            untranslated = [line.strip() for line in f if line.strip()]
    say(step='Building it for this Mac', done=.35, report=report, untranslated=untranslated)
    shutil.copyfile(builder.image_of(exe, code), os.path.join(work, 'program.exe'))
    with open(os.path.join(code, 'names.c'), 'w') as f:
        f.write(builder.names(recipe['id'], recipe.get('start_in', ''), builder.is_64_bit(exe), recipe['program']['path'], higher_level=recipe.get('higher_level_device', False)))
    compiler = os.path.join(HERE, 'compiler')
    extra_objects = []
    if mono := beside_module('unity').mono_game(look, exe):
        report, extra_objects = beside_module('unity_build').build_icalls(
            mono, work, code, objects, compiler, HERE, report, untranslated, run, bundled, say, Problem)

    def build(file):
        made = os.path.join(objects, file[:-2] + '.o')
        run(bundled('compiler', 'bin', 'clang'), *builder.FLAGS, '-resource-dir', os.path.join(compiler, 'clang'), '-I', os.path.join(HERE, 'convert'), '-I', code,
            '-c', os.path.join(code, file), '-o', made, cwd=work)
        builder.loosen(made)

    library = os.path.join(work, name)
    sources = builder.compile_all(code, build, lambda part: say(step='Building it for this Mac', done=round(.35 + .4 * part, 3)))
    objects_built = [os.path.join(objects, n[:-2] + '.o') for n in sorted(sources)] + extra_objects
    run(bundled('compiler', 'bin', 'ld64.lld'), '-dylib', '-arch', 'arm64', '-platform_version', 'macos', '13.0', '13.0', '-undefined', 'dynamic_lookup',
        '-install_name', '@rpath/' + name, '-o', library, *objects_built)
    return library


def make_icon(exe, work):
    """The program's largest icon. An app without one still works."""
    try:
        ico, icns = os.path.join(work, 'game.ico'), os.path.join(work, 'game.icns')
        run(sys.executable, '-IB', os.path.join(HERE, 'convert_alone.py'), '--icon', exe, ico)
        run(bundled('icon'), ico, icns)
        return icns
    except Problem:
        return None


def try_out(recipe, runner, work):
    return beside_module('trial').try_out(recipe, runner, work, capture, run, find_tool, Problem, beside_module)


def make_app(recipe, root, exe, work, anyway=False, support=None):
    recipe = dict(recipe)  # what turns up in the trial goes into this one
    found = findings(exe)
    if refusal := check_game_module().refusal(found):
        what, more, may_try = refusal
        if not (anyway and may_try):
            raise Problem(what, more, anyway=may_try)
    others, nearby, trial, found_modules = (beside_module(name) for name in ('more_programs', 'nearby_programs', 'trial', 'found_modules'))
    more = others.find(recipe, root, Problem)
    contents = os.path.join(work, recipe['title'] + '.app', 'Contents')
    game = os.path.join(contents, 'Resources/game')
    for folder in ('MacOS', 'Frameworks', 'Resources/game'):
        os.makedirs(os.path.join(contents, folder))
    say(step='Copying the game', done=.05)
    modules, runtimes = copy_game(recipe, root, game), beside_module('runtimes')
    asks = [(exe, runtimes.named(recipe, modules)), *((path, others.modules_of(program, root)) for program, path in more)]
    if lacking := sorted({name for ask in asks for name in runtimes.needed(capture, child_environment(), *ask)}):
        raise Problem(*runtimes.refusal(lacking))
    write_manifest(game, os.path.join(contents, 'Resources', MANIFEST))
    beside_module('player_files').carry(root, os.path.join(contents, 'Resources'))
    builder = beside_module('build_code')
    large = os.path.getsize(exe) > builder.LARGE
    say(step='Reading the program. A large one takes a few minutes' if large else 'Reading the program', done=.1)
    play, same = found_modules.Play(support, recipe['id'], beside_module('unity').plugins(game, exe)), lambda path: builder.is_64_bit(path) == builder.is_64_bit(exe)
    library, extra = play.convert(work, modules, same, lambda modules: make_code(recipe, exe, work, modules, game), say, Problem)
    say(step='Putting the app together', done=.8)
    runner, runner_for = os.path.join(contents, 'MacOS', recipe['id']), lambda exe: bundled('runner64' if builder.is_64_bit(exe) else 'runner')
    shutil.copy(runner_for(exe), runner)
    shutil.copy(library, os.path.join(contents, 'Frameworks'))
    for name in os.listdir(os.path.join(HERE, 'libraries')):
        shutil.copy(os.path.join(HERE, 'libraries', name), os.path.join(contents, 'Frameworks'))
    if mono := beside_module('unity').mono_game(root, exe):
        beside_module('unity_build').carry_runtime(mono, contents, HERE, Problem)
    shutil.copytree(os.path.join(HERE, 'rr95data'), os.path.join(contents, 'Resources/rr95data'))
    shutil.copytree(os.path.join(HERE, 'licences'), os.path.join(contents, 'Resources/licences'))
    info = {'CFBundleName': recipe['title'], 'CFBundleDisplayName': recipe['title'], 'CFBundleExecutable': recipe['id'],
            'CFBundleIdentifier': f'local.homeport.{recipe["id"]}', 'CFBundlePackageType': 'APPL', 'CFBundleShortVersionString': '1.0',
            'CFBundleVersion': '1', 'CFBundleInfoDictionaryVersion': '6.0', 'LSMinimumSystemVersion': '15.0', 'NSHighResolutionCapable': True,
            'LSApplicationCategoryType': 'public.app-category.games', MARK: recipe['id'], 'HomeportSettings': 4,
            'NSMicrophoneUsageDescription': 'The game records sound, for example to talk to other players.', **beside_module('replacing').mark(HERE)}
    def add(more, first=1):
        for other in others.add(recipe, more, root, work, contents, make_code, runner_for, lambda p: say(step=f'Reading {os.path.basename(p["path"])}', done=.1), first):
            run(find_tool('codesign'), '--force', '--sign', '-', other)

    def describe():
        if ready := others.for_the_window(recipe):
            info['HomeportSetUp'] = ready
        with open(os.path.join(contents, 'Info.plist'), 'wb') as f:
            plistlib.dump(info, f)

    def also(asked):
        had = recipe.get('programs') or []
        fit = lambda path: not check_game_module().refusal(findings(path)) and not runtimes.needed(capture, child_environment(), path, [])
        if not (more := others.newly(recipe, root, asked, fit)):
            return False
        recipe['programs'] = [*had, *(program for program, _ in more)]
        try:
            add(more, len(had) + 1)
        except Problem as why:
            recipe['programs'] = had
            others.write_list(recipe, os.path.join(contents, 'Resources'))
            say(warning=f'A program of the game was not converted: {why} {why.detail}'.strip())
            return False
        describe()
        sign(contents, app)
        return bool(say(step='Trying it out', done=.9)) or True

    app = os.path.dirname(contents)
    add(more)
    icon = make_icon(exe, work)
    if icon:
        shutil.copy(icon, os.path.join(contents, 'Resources/game.icns'))
        info['CFBundleIconFile'] = 'game'
    describe()
    also([*([] if 'programs' in recipe else nearby.named(exe, root)), *play.programs()])
    sign(contents, app)
    say(step='Trying it out', done=.9)

    def again(more, without, words):
        say(step=words, done=.35)
        try:
            shutil.copy(make_code(recipe, exe, work, more, game, without), os.path.join(contents, 'Frameworks'))
        except Problem as why:  # so far it did without
            return say(warning=f'That part was not converted: {why} {why.detail}'.strip())
        sign(contents, app)
        say(step='Trying it out', done=.9)
        return True

    try:
        picture, warnings = found_modules.until_all_is_there(work, recipe['id'], modules, lambda: try_out(recipe, runner, work), again,
                                                             lambda names: Problem(*runtimes.refusal(names)), also, extra)
    except Problem as why:  # it may ask for its own settings program, which the player starts beside Play
        told = others.set_up_first(recipe, contents, why, lambda: also(nearby.setups(exe, root)), lambda path: trial.starts(path, capture))
        if not told:
            raise
        picture, warnings = None, [told]
    for warning in warnings:
        say(warning=warning)
    if picture:
        shutil.copy(picture, os.path.join(contents, 'Resources/picture.png'))
    sign(contents, app)
    run(find_tool('codesign'), '--verify', '--deep', '--strict', app)
    return app


def sign(contents, app):
    """For this Mac only."""
    codesign = find_tool('codesign')
    libraries = os.path.join(contents, 'Frameworks')
    run(codesign, '--force', '--sign', '-', *(os.path.join(libraries, n) for n in sorted(os.listdir(libraries))))
    run(codesign, '--force', '--sign', '-', app)


def ensure_replaceable(target, folder):
    if not os.path.lexists(target):
        return
    if not beside_module('replacing').is_marked(target, MARK):
        raise Problem(f'There is already something else called {os.path.basename(target)} in {folder}.', 'Move or rename it, then try again.')


def put(app, folder, recipe_id=None, support=None):
    """The finished app takes its place in one step; an older one made here is replaced, and with it the game's files in
    the player's copy, keeping saves. When anything fails, the old app and that copy are as they were."""
    os.makedirs(folder, exist_ok=True)
    target = os.path.join(folder, os.path.basename(app))
    ensure_replaceable(target, folder)
    if recipe_id is None:
        try:
            with open(os.path.join(app, 'Contents/Info.plist'), 'rb') as f:
                recipe_id = plistlib.load(f).get(MARK)
        except Exception:
            recipe_id = None
    if support is None:
        support = os.path.join(os.path.expanduser('~'), 'Library', 'Application Support')
    replacing, there = beside_module('replacing'), os.path.lexists(target)
    copy = lambda what, into: run(find_tool('cp'), '-cpR', what, into)
    files = replacing.Files(support, recipe_id, SUPPORT_MANIFEST, copy) if recipe_id else None
    if not replacing.put(app, target, copy, files, lambda beside: refresh_support(target if there else None, app, recipe_id, beside)):
        raise Problem(f'{os.path.basename(target)[:-4]} is open.', 'Quit it and try again.')
    return target


def make(place, folder, wanted, support=None, anyway=False, keep=None):
    if not os.path.exists(place):
        raise Problem('That file is no longer there.')
    original = place
    if support is not None:
        support = os.path.abspath(support)
    with tempfile.TemporaryDirectory(prefix='homeport-') as work:
        work, kept = os.path.realpath(work), beside_module('room').Kept(keep)
        say(step='Looking at your copy', done=.02)
        kept.make_room(work)
        name, kind, packed = os.path.basename(original.rstrip('/')), None, beside_module('peel').packed
        program = place.lower().endswith('.exe')
        if os.path.isfile(place) and not program:
            zipped = zipfile.is_zipfile(place)
            kind = 'zip' if zipped else None
            if packed(place):
                place = unpack_layers(place, name, work, wanted, kind, kept=kept)
            elif zipped:
                place = unpack(place, os.path.join(work, 'copy'))
            else:
                raise Problem('Choose the game\'s folder, its .zip or its .exe.')
        try:
            try:
                recipe, root, exe = find_game(place, wanted)
            except Problem:
                if place != original or not packed(place):
                    raise
                place = unpack_layers(place, name, work, wanted, kept=kept)
                recipe, root, exe = find_game(place, wanted)
        except Problem as problem:
            if not wanted and (problem.show_report or str(problem) == 'There is no Windows program (.exe) in there.'):
                report = examine_copy(place, name, work, kind)
                if report and (problem.show_report or report.get('verdict') != 'nothing'):
                    say(checked=report)
            raise
        say(game=recipe['id'])
        beside_module('terms').in_game(root)
        ensure_replaceable(os.path.join(folder, recipe['title'] + '.app'), folder)
        try:
            app = put(make_app(recipe, root, exe, work, anyway, support), folder, recipe['id'], support)
        finally:    # also when the making failed: then it is tried again soon
            if hasattr(kept, 'fresh'):
                kept.keep(*kept.fresh)
        beside_module('found_modules').Play(support, recipe['id']).done()
        say(app=app, game=recipe['id'])


def check(place):
    if not os.path.exists(place):
        raise Problem('That file is no longer there.')
    with tempfile.TemporaryDirectory(prefix='homeport-') as work:
        try:
            report = examine_copy(place, os.path.basename(place.rstrip('/')), work)
            if not report:
                raise Problem('This copy could not be read.')
            if report['verdict'] == 'unpack' and any(l['tool'] for l in report['layers']) and beside_module('peel').packed(place):
                report['opens'] = True      # adding it unpacks it first
                report['advice'].insert(0, 'Homeport can try to unpack it by itself, without running anything in it. If a game from its list is inside, it is added.')
            say(checked=report)
        except (zipfile.BadZipFile, NotImplementedError):
            raise Problem('This .zip could not be opened. It may be damaged.')
        except RuntimeError:
            raise Problem('This .zip has a password.')


def peel_only(place, folder, note=None):
    """The loose game in a folder of its own, for a game that is not on the list."""
    if not os.path.exists(place):
        raise Problem('That file is no longer there.')
    if os.path.lexists(folder):
        raise Problem(f'{os.path.basename(folder)} is there already.', 'Name a new folder.')
    if note:
        with open(note, 'rb') as f:
            note = f.read(65536)
    if not beside_module('peel').packed(place):
        raise Problem('There is nothing to unpack in there.')
    os.makedirs(os.path.dirname(folder), exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='homeport-', dir=os.path.dirname(folder)) as work:
        os.rename(unpack_layers(place, os.path.basename(place.rstrip('/')), work, wanted=True, note=note), folder)
    say(loose=folder)


def main():
    signal.signal(signal.SIGTERM, request_stop)
    signal.signal(signal.SIGINT, request_stop)
    if os.environ.get('HOMEPORT_PROCESS_GROUP') == '1':
        try:
            os.setpgrp()
        except OSError:
            pass
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest='what', required=True)
    m = sub.add_parser('make')
    m.add_argument('place')
    m.add_argument('folder')
    m.add_argument('--game')
    m.add_argument('--support')
    m.add_argument('--anyway', action='store_true')
    m.add_argument('--keep')       # a folder for what was unpacked
    sub.add_parser('check').add_argument('place')
    p = sub.add_parser('peel')
    p.add_argument('place')
    p.add_argument('folder')
    p.add_argument('--note')
    for one in (m, p): one.add_argument('--agreed', action='append', default=[])      # the id of terms that were read
    a = ap.parse_args()
    beside_module('terms').begin(say, getattr(a, 'support', None), getattr(a, 'agreed', None))
    try:
        recipes()
        for item in list(RECIPE_PROBLEMS):
            say(warning=f'A game recipe in Homeport is broken: {item}')
        if a.what == 'make':
            make(a.place, os.path.abspath(a.folder), a.game, a.support, a.anyway, a.keep)
        elif a.what == 'peel':
            peel_only(a.place, os.path.abspath(a.folder), a.note)
        else:
            check(a.place)
    except Problem as p:
        say(error=str(p), detail=p.detail, **({'mac': True} if p.mac else {}), **({'anyway': True} if p.anyway else {}))
        sys.exit(1)
    except OSError as e:
        full = e.errno == 28
        say(error='The disk is full.' if full else 'A file could not be read or written.', detail=str(e), **({'mac': True} if full else {}))
        sys.exit(1)


if __name__ == '__main__':
    main()
