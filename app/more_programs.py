"""The other programs of a game, beside the one that `program` names: a setup, a launcher's game, a small helper. Each becomes a Mac
program of its own in the same app, and they start each other as on Windows (kit/src/platform/posix/processes.c)."""
import hashlib, os, re, shutil

from runtimes import microsoft
import nearby_programs

KEYS = {'path', 'sha256', 'role', 'title', 'modules'}
# What it is for the player. "setup": Homeport offers it beside Play. "helper": it has nothing to do without the others, and ends with them.
ROLES = ('part', 'setup', 'helper')
MOST = 8
LIBRARY = b'@rpath/libgame.dylib\0'     # in the runner; a name of the same length takes its place


def problems(programs, first, safe):
    """What is wrong with a recipe's list. `first` is the path of its main program, safe(path) says whether one stays in the game."""
    if programs is None:
        return []
    if not isinstance(programs, list) or not all(isinstance(p, dict) for p in programs) or len(programs) > MOST:
        return [f'programs must be a list of at most {MOST} objects']
    errors, seen = [], {str(first).lower()}
    for program in programs:
        path = program.get('path')
        if unknown := sorted(set(program) - KEYS):
            errors.append(f'unknown field in programs: {", ".join(unknown)}')
        if not safe(path) or '\t' in path or '\n' in path:
            errors.append('programs: path must be a relative path inside the game')
        elif path.lower() in seen:
            errors.append(f'programs: {path} is there twice')
        else:
            seen.add(path.lower())
        if not isinstance(program.get('sha256'), str) or not re.fullmatch('[0-9a-f]{64}', program['sha256']):
            errors.append('programs: sha256 must be 64 lowercase hex digits')
        if program.get('role') not in ROLES:
            errors.append(f'programs: role must be one of {", ".join(ROLES)}')
        title = program.get('title', '' if program.get('role') == 'setup' else 'none')
        if not isinstance(title, str) or not title.strip():
            errors.append('programs: a setup must have a title')
        modules = program.get('modules', [])
        if not isinstance(modules, list) or not all(isinstance(m, str) and safe(m) for m in modules):
            errors.append('programs: modules must be a list of relative DLL paths')
    return errors


def find(recipe, root, problem=ValueError):
    """[(program, its .exe in the copy)] in the recipe's order. Names match without regard to case. problem(what, more) is raised."""
    found = []
    for program in recipe.get('programs') or []:
        path = beside(root, program['path'])
        if not path:
            raise problem('Some of the game\'s programs are missing.', f'There is no {program["path"]} in it. Choose the whole folder or .zip, not only the .exe.')
        with open(path, 'rb') as f:
            if hashlib.sha256(f.read()).hexdigest() != program['sha256']:
                raise problem(f'This is another version of {recipe["title"]}.', f'Its {program["path"]} is not the one that Homeport knows.')
        found.append((program, path))
    return found


def beside(root, rel):
    """The file that a path in another case means, or None."""
    here = root
    for part in rel.split('/'):
        try:
            name = next(n for n in sorted(os.listdir(here), key=lambda n: n != part) if n.lower() == part.lower())
        except (OSError, StopIteration):
            return None
        here = os.path.join(here, name)
    return here if os.path.isfile(here) and not os.path.islink(here) else None


def modules_of(program, root):
    return [path for path in (beside(root, name) for name in program.get('modules', [])) if path]


def runner_name(recipe, number):
    return f'{recipe["id"]}-{number}'


def library_name(number):
    return f'libgam{number}.dylib'


def write_list(recipe, resources):
    """programs.txt, by which the kit knows which program is which. The role of the first is one that the kit has no meaning for."""
    lines = [('game', recipe['id'], recipe['program']['path'])]
    lines += [(p['role'], runner_name(recipe, n), p['path']) for n, p in enumerate(recipe.get('programs') or [], 1)]
    if len(lines) > 1:
        with open(os.path.join(resources, 'programs.txt'), 'w', encoding='utf-8') as f:
            f.writelines('\t'.join(line) + '\n' for line in lines)


def set_up_first(recipe, contents, why, find, starts):
    """What to tell the player about a game that asked for its own settings program in its trial, when that is in the app and starts. Or None."""
    if not getattr(why, 'asks', False) or not (for_the_window(recipe) or find()):
        return None
    ready = [p for p in for_the_window(recipe) if starts(os.path.join(contents, 'MacOS', p['runner']))]
    return ready and f'{recipe["title"]} wants to be set up first: use "{ready[0]["title"]}" beside Play once. {why.detail}'


def for_the_window(recipe):
    """What goes into Info.plist: the programs that the player may start, with the files of their runners, which want a signature of their own."""
    return [{'title': p['title'], 'runner': runner_name(recipe, n)} for n, p in enumerate(recipe.get('programs') or [], 1) if p['role'] == 'setup']


def put_runner(plain, target, library):
    """A copy of the runner that loads another library than libgame.dylib."""
    with open(plain, 'rb') as f:
        data = f.read()
    name = b'@rpath/' + library.encode() + b'\0'
    if data.count(LIBRARY) != 1 or len(name) != len(LIBRARY):
        raise ValueError('Homeport is incomplete.', 'Its runner does not name the game\'s library once.')
    with open(target, 'wb') as f:
        f.write(data.replace(LIBRARY, name))
    shutil.copymode(plain, target)


def newly(recipe, root, asked, fit):
    """[(program, its .exe)] as find() gives them, for those that the game tried to start in its trial, (role, path), and that the recipe does not
    name. fit(path) says whether Homeport can do one: a game may ask for much that it does without. A setup gets a title for its button."""
    known, found = {p['path'].lower() for p in (recipe['program'], *(recipe.get('programs') or []))}, []
    for role, rel in asked:
        path = beside(root, rel)
        if not path or '\t' in rel or rel.lower() in known or len(known) > MOST or microsoft.is_microsofts(path) or not fit(path):
            continue
        known.add(rel.lower())
        with open(path, 'rb') as f:
            sha256 = hashlib.sha256(f.read()).hexdigest()
        program = {'path': os.path.relpath(path, root), 'sha256': sha256, 'role': role}
        if role == 'setup':
            program['title'] = nearby_programs.title_of(rel, {p.get('title') for p in (*(recipe.get('programs') or []), *(p for p, _ in found))})
        found.append((program, path))
    return found


def add(recipe, found, root, work, contents, make_code, runner_for, told, first=1):
    """Converts and builds each program into the app. make_code(recipe, exe, folder, modules, look, name) gives the library, and
    told(program) says before each what is next. The first of them has the number `first`. Returns the paths of the runners, which want a signature of their own."""
    game, runners = os.path.join(contents, 'Resources/game'), []
    for number, (program, exe) in enumerate(found, first):
        told(program)
        folder = os.path.join(work, f'program{number}')
        shutil.rmtree(folder, ignore_errors=True)
        os.makedirs(folder)
        own = {key: value for key, value in recipe.items() if key not in ('starts', 'args', 'modules')}
        library = make_code({**own, 'program': program}, exe, folder, modules_of(program, root), game, name=library_name(number))
        shutil.copy(library, os.path.join(contents, 'Frameworks', library_name(number)))
        runners.append(os.path.join(contents, 'MacOS', runner_name(recipe, number)))
        put_runner(runner_for(exe), runners[-1], library_name(number))
        target = os.path.join(game, *program['path'].split('/'))    # the others look whether it is there
        os.makedirs(os.path.dirname(target), exist_ok=True)
        if not os.path.exists(target):
            shutil.copyfile(exe, target)
    write_list(recipe, os.path.join(contents, 'Resources'))
    return runners
