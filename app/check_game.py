"""Says what a player's copy of a game is and what stands between it and a Mac app. Reads files, never runs them and
never unpacks more than the programs. Used by make_game.py check.

    examine(place, work, survey, listed) -> {"name", "kind", "verdict", "title", "advice", "game", "programs"}

verdict: listed   on Homeport's list, ready to add      version  a listed game, but another version of it
         maybe    nothing it asks for is known to lack  work     needs things Homeport does not have yet
         unpack   an archive or installer around it     never    protection or anti-cheat that cannot be converted
         nothing  no Windows program in there"""
import os, re, zipfile

MOST_FILES, LARGEST = 50000, 200 << 20
# Programs that come with a game and are not it.
HELPERS = (r'unins.*|uninst.*|.*redist.*|dx(web)?setup.*|directx.*|dotnet.*|oalinst.*|physx.*|crash.*|.*report(er)?\d*|.*updat.*|.*patch.*|.*regfix.*|activat.*|'
           r'touchup.*|cleanup.*|.*helper.*|.*server.*|.*editor.*|vc_?.*x(86|64).*|pbsvc.*|punkbuster.*|gamespy.*|register.*|config.*|.*launcher.*|autorun.*')
SETUP = r'(setup|install).*|.*(setup|installer)'
STARTS = [(b'Rar!\x1a\x07', 'archive', 'a RAR archive'), (b'7z\xbc\xaf\x27\x1c', 'archive', 'a 7-Zip archive'), (b'ArC\x01', 'packed', 'a FreeArc archive'),
          (b'MSCF', 'archive', 'a Windows cabinet'), (b'ISc(', 'installer', 'an InstallShield cabinet'),
          (b'\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1', 'installer', 'a Windows Installer package')]
INSTALLERS = [(b'Inno Setup', 'an Inno Setup installer'), (b'Nullsoft', 'an NSIS installer'), (b'InstallShield', 'an InstallShield installer'),
              (b'Setup Factory', 'a Setup Factory installer'), (b'ADVINSTSFX', 'an Advanced Installer package'), (b'7-Zip SFX', 'an archive that opens itself'),
              (b'WinRAR SFX', 'an archive that opens itself')]
OPEN = {'archive': 'Open it with The Unarchiver or Keka, which are free, then check the folder that comes out.',
        'disc': 'Double-click it in Finder to open the disc, then check what is on it.',
        'packed': 'Homeport cannot open this kind of archive.',
        'installer': 'Install the game on a Windows PC, then copy its folder here and check that.'}


def kind_of(path):
    """What a file is by its first bytes: (kind, words), or None for everything else."""
    try:
        with open(path, 'rb') as f:
            head = f.read(16)
            for start, kind, words in STARTS:
                if head.startswith(start):
                    return kind, words
            f.seek(0x8001)
            if f.read(5) in (b'CD001', b'BEA01'):
                return 'disc', 'a disc image'
            if head[:2] == b'MZ':
                f.seek(0)
                text = f.read(3 << 20)
                f.seek(max(os.path.getsize(path) - 65536, 0))
                text += f.read()
                for mark, words in INSTALLERS:
                    if mark in text:
                        return 'installer', words
    except OSError:
        pass
    return None


def rank(path, size):
    """The game itself first: not a helper, near the top, large."""
    name = os.path.splitext(os.path.basename(path))[0].lower()
    return bool(re.fullmatch(HELPERS, name)), bool(re.fullmatch(SETUP, name)), path.count('/'), -size


def listing(place):
    """Every file as (path inside, size). Nothing is opened."""
    if zipfile.is_zipfile(place) and not place.lower().endswith('.exe'):
        with zipfile.ZipFile(place) as z:
            return [(i.filename, i.file_size) for i in z.infolist()[:MOST_FILES] if not i.is_dir()]
    if os.path.isfile(place):
        return [(os.path.basename(place), os.path.getsize(place))]
    out = []
    for folder, folders, names in os.walk(place):
        folders.sort()
        for name in sorted(names):
            path = os.path.join(folder, name)
            if not os.path.islink(path):
                out.append((os.path.relpath(path, place), os.path.getsize(path)))
        if len(out) > MOST_FILES:
            break
    return out[:MOST_FILES]


def from_zip(place, files, wanted, work):
    """The wanted programs, with empty stand-ins for the files beside them: what lies beside a program says a lot about it."""
    root = os.path.join(work, 'look')
    with zipfile.ZipFile(place) as z:
        for name, size in files:
            target = os.path.realpath(os.path.join(root, name))
            if not target.startswith(os.path.realpath(root) + os.sep):
                continue
            os.makedirs(os.path.dirname(target), exist_ok=True)
            with open(target, 'wb') as out:
                if name in wanted:
                    with z.open(name) as source:
                        for part in iter(lambda: source.read(1 << 20), b''):
                            out.write(part)
    return root


def program(path, inside, size, survey):
    found = survey(path)
    machine = next((f['what'] for f in found if f['kind'] == 'processor'), '')
    return {'name': os.path.basename(inside), 'path': inside, 'size': size, 'machine': machine,
            'engine': next((f['what'] for f in found if f['kind'] == 'engine'), ''), 'found': found}


def judge(found):
    """verdict, title, advice of one program."""
    never = [f['what'] for f in found if f['state'] == 'never']
    machine = next((f for f in found if f['kind'] == 'processor'), None)
    missing = [f for f in found if f['state'] == 'missing' and f['kind'] not in ('package', 'processor')]
    if never:
        return 'never', 'This copy is locked', [f'It is protected by {" and ".join(never)}, which only works on Windows.',
                                                'A copy sold without protection, for example from GOG, may work.']
    if machine and machine['state'] == 'missing':
        what = machine['what']
        advice = {'64': 'Homeport turns 32-bit programs into Mac apps. If the game also came in a 32-bit version, check that one.',
                  '.N': 'It is not made of machine code. Look for a Mac version that uses Mono or .NET.',
                  '16': 'It is older than what Homeport can convert.'}.get(what[:2], 'DOSBox, which is free, runs these on a Mac.' if 'DOS' in what else machine['more'])
        return 'work', f'It is a {what} program' if what != 'not a Windows program' else 'It is not a Windows program', [advice] if advice else []
    if missing:
        count = len(missing)
        return 'work', 'Not yet', [f'It asks for {count} thing{"s" if count > 1 else ""} that Homeport does not have yet.', 'Send the report to whoever looks after Homeport: it says what to add.']
    return 'maybe', 'It looks possible', ['Nothing it asks for is known to be missing.', 'Each game is tested before it goes on the list. Send the report to have it looked at.']


def examine(place, work, survey, listed):
    """`survey` gives the findings of one program, `listed` says (id, title, right version) of a program on the list."""
    name = os.path.basename(place.rstrip('/'))
    folder, zipped = os.path.isdir(place), not os.path.isdir(place) and zipfile.is_zipfile(place) and not place.lower().endswith('.exe')
    result = {'name': name, 'kind': 'folder' if folder else 'zip' if zipped else 'file', 'verdict': 'nothing', 'title': 'No Windows program in here',
              'advice': ['Choose the folder that holds the game\'s .exe.'], 'game': None, 'programs': []}
    if not folder and not zipped and not place.lower().endswith('.exe'):
        what = kind_of(place)
        if what:
            result.update(verdict='unpack', title=f'This is {what[1]}', advice=[OPEN[what[0]]])
        return result
    files = listing(place)
    programs = sorted(((n, s) for n, s in files if n.lower().endswith('.exe') and not os.path.basename(n).startswith('._') and s <= LARGEST), key=lambda f: rank(*f))[:8]
    root = from_zip(place, files, {n for n, _ in programs}, work) if zipped else place if folder else os.path.dirname(place)
    for inside, size in programs:
        known = listed(os.path.join(root, inside))
        if known:
            game, title, right = known
            words = [f'{title} is on the list. Homeport can make it into a Mac app now.'] if right else [f'Homeport knows {title}, but not this version of it.']
            result.update(verdict='listed' if right else 'version', title=f'This is {title}' if right else f'Another version of {title}', advice=words, game=game)
            if right:
                result['programs'] = [program(os.path.join(root, inside), inside, size, survey)]
                return result
    # Packages around a game, told by what they are and not only by their names.
    tops = [n for n, _ in files if n.count('/') <= 1]
    steps = [n for n in tops if re.match(r'step \d+ *-', os.path.basename(n), re.I) or os.path.basename(n).lower() in ('data_xe.bin', 'data_so.bin')]
    packs = {}
    for inside, _ in [] if zipped else [f for f in files if f[0].count('/') <= 1][:400]:
        what = kind_of(os.path.join(root, inside))
        if what:
            packs.setdefault(what, inside)
    if zipped:
        for inside, _ in files:
            end = os.path.splitext(inside)[1].lower()
            if end in ('.rar', '.7z', '.iso'):
                packs.setdefault(('disc', 'a disc image') if end == '.iso' else ('archive', f'a {end[1:].upper()} archive'), inside)
        for inside, _ in programs:
            what = kind_of(os.path.join(root, inside))
            if what:
                packs.setdefault(what, inside)
    games = [(n, s) for n, s in programs if not (kind_of(os.path.join(root, n)) or rank(n, s)[0] or rank(n, s)[1])]
    if result['game']:
        games = games[:1]
    elif steps:
        result.update(verdict='unpack', title='This is a repack, not the game', advice=[
            'Do not run its steps, here or on a PC. Packages like this often carry tools that switch off virus protection.',
            'Use your own copy: the installed folder from a PC, your disc, or a shop that sells the game without protection.'])
    elif packs and not games:
        (kind, words), inside = next(iter(packs.items()))
        result.update(verdict='unpack', title=f'The game is still packed: {os.path.basename(inside)} is {words}', advice=[OPEN[kind]])
    result['programs'] = [program(os.path.join(root, n), n, s, survey) for n, s in ([] if steps else games or ([] if packs else programs[:1]))[:3]]
    if result['verdict'] == 'nothing' and result['programs']:
        verdict, title, advice = judge(result['programs'][0]['found'])
        result.update(verdict=verdict, title=title, advice=advice)
    return result
