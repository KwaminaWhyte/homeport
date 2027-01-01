"""Any Windows game, also one that nobody wrote a recipe for: what a recipe says is read from the game itself.

A recipe in games/ is only what is known of a game beyond that: its keys, how far it was tried. Without one the title, the maker and the
year come from Unity's app.info or the program's version resource, all files of the game are taken along, its DLLs are found by the
converter and by the trial, and what the trial showed is told on the game's page. Such a recipe has `own` and follows the same schema. It
lies in Application Support/Homeport/Games, so that the window can show the game while it is made, and in the app that is made."""
import datetime, functools, hashlib, json, os, re, sys, unicodedata

import check_game, unity

HERE = os.path.dirname(os.path.abspath(__file__))
FOLDER, INSIDE = os.path.join('Homeport', 'Games'), 'homeport-game.json'    # below Application Support, and in the app's Resources
PREFIX = 'win-'     # of the ids: a game's folder in Application Support must not be that of a Mac program of the same name
NEW = 'Homeport was not tried with this game before.'
TINTS = ('4B6CB7', '8C4A9E', 'B5523B', '3E8E7E', 'A8743A', '5B7F3A', '9B3B5A', '4A7A9C')
# What a program says of itself and that is not the name of a game: that of its engine, or words that stood there from the start.
NO_TITLE = re.compile(r"(?i)unity ?(player|engine)?|unreal ?engine.*|ue\d.*|bootstrap ?packaged ?game.*|(the |my |new )?(unity )?(game|project|application|app|program|product|client|main|"
                      r"start|play|player|launcher|win(dows)?|win32|win64|x64|x86|bin|copy|loose|layers|engine|setup|install(er)?|untitled|default ?company)\d*|product ?name|company ?name|todo\b.*|"
                      r"adobe.*|macromedia.*|shockwave.*|nw\.?js|electron|chromium|godot.*|ren'?py|game ?maker.*|rpg ?maker.*|rgss.*|autoit.*|installshield.*|microsoft.*|\W*")
INNER = re.compile(r'(?i)bin(aries|32|64)?|win(32|64|dows)?(_shipping)?|wingdk|x(86|64)(_64)?|system|release|retail|exe')     # a game keeps its program in one of these and its files beside it
NO_GAME = re.compile(r'(?i)(unins|uninst|.*redist|dx(web)?setup|vc_?.*x(86|64)$|dotnet|oalinst|physx|directx).*')


@functools.lru_cache(maxsize=256)
def facts(exe):
    """The text of the program's version resource, by its keys in small letters."""
    if os.path.isdir(os.path.join(HERE, 'packages')) and os.path.join(HERE, 'packages') not in sys.path:
        sys.path.append(os.path.join(HERE, 'packages'))
    out = {}
    try:
        import pefile
        pe = pefile.PE(exe, fast_load=True)
        pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_RESOURCE']])
        for info in getattr(pe, 'FileInfo', []):
            for entry in info:
                for table in getattr(entry, 'StringTable', []):
                    for key, value in table.entries.items():
                        out.setdefault(key.decode('utf-8', 'replace').lower(), value.decode('utf-8', 'replace').strip('\0 \t\r\n'))
        pe.close()
    except Exception:       # a resource may hold anything, and the game can do without
        pass
    return out


def clean(text):
    """A title that can be the name of a file: on one line, without marks and separators."""
    text = re.sub(r'[™®©]|\((tm|r|c)\)', '', unicodedata.normalize('NFC', text or ''), flags=re.I)
    text = ''.join(' ' if c in '/\\' or unicodedata.category(c).startswith('C') else c for c in text)
    return re.sub(r'\s+', ' ', text).strip(' ._-')[:80].strip()


def from_name(name):
    """`hollow_knight`, `HollowKnight-Win64-Shipping`: Hollow Knight."""
    name = re.sub(r'(?i)[-_ .]+(win(32|64|dows)?|x(86|64)|shipping|release|final|32|64)(?=$|[-_ .])', '', name)
    name = re.sub(r'(?<=[a-z])(?=[A-Z])', ' ', re.sub(r'[_\-.]+', ' ', name)).strip()
    return clean(' '.join(w[:1].upper() + w[1:] for w in name.split()) if name == name.lower() else name)


def slug(title):
    plain = unicodedata.normalize('NFKD', title).encode('ascii', 'ignore').decode().lower()
    return re.sub(r'[^a-z0-9]+', '-', plain.replace("'", '')).strip('-')


def id_of(title):
    """The same for each version of a game, so that a newer one finds the saves. A title with hardly a Latin letter has a number."""
    name = slug(title)[:48].strip('-')
    return PREFIX + (name if len(name) > 1 else hashlib.sha256(title.encode()).hexdigest()[:10])


def same_as_folder(own, product, folders):
    """Whether the program and its folder bear one name of two words or more, and the product in its resource a wholly other one: that is then
    the engine's. TrackmaniaTurbo.exe in the folder Trackmania Turbo calls itself ManiaPlanet."""
    words = lambda text: {w for w in slug(from_name(text)).split('-') if len(w) > 2}
    packed = slug(own).replace('-', '')
    return bool(product) and len(words(own)) > 1 and not words(own) & words(product) and any(slug(f).replace('-', '').startswith(packed) for f in folders if f)


def named(exe, name=''):
    """(title, maker). `name` is that of the copy, for when the game says nothing."""
    folder, stem = os.path.dirname(os.path.abspath(exe)), os.path.splitext(os.path.basename(exe))[0]
    lines, said = [], facts(exe)
    try:
        with open(os.path.join(folder, stem + '_Data', 'app.info'), encoding='utf-8', errors='replace') as f:
            lines = f.read(2000).splitlines()
    except OSError:
        pass
    company, product = ([*lines, '', ''])[:2]
    titles = [clean(product), clean(said.get('productname')), clean(said.get('filedescription')), from_name(stem), from_name(os.path.splitext(name)[0]), clean(stem)]
    makers = [clean(company), clean(said.get('companyname'))]
    if not titles[0] and same_as_folder(titles[3], titles[1], (name, os.path.basename(folder))):
        titles.insert(0, titles[3])
    fit = lambda text: text and not NO_TITLE.fullmatch(text) and not text.lower().endswith('.exe')
    return next(filter(fit, titles), clean(stem) or 'Windows game'), next(filter(fit, makers), 'Unknown maker')


def year_of(exe):
    """The last year of its copyright line, or None: a year that is not known is not told."""
    said = facts(exe)
    years = [int(y) for y in re.findall(r'(?<!\d)(19[89]\d|20\d\d)(?!\d)', f"{said.get('legalcopyright', '')}")]
    years = [y for y in years if y <= datetime.date.today().year]
    return max(years) if years else None


def everyones(folder):
    """A folder that holds more than one game, such as Downloads: a program from there is taken alone."""
    folder, home = os.path.realpath(folder), os.path.realpath(os.path.expanduser('~'))
    return folder in (home, '/', '/Applications', '/Users', *(os.path.join(home, n) for n in ('Desktop', 'Downloads', 'Documents', 'Applications'))) or os.path.dirname(folder) == '/Volumes'


def root_of(exe, place):
    """The game's own folder: the program's, or the one above when that is a folder for programs, as in Game/Binaries/Win64. Never above
    the folder that the player chose."""
    top = os.path.realpath(place) if os.path.isdir(place) else None
    root = os.path.dirname(os.path.realpath(exe))
    deep = False
    while INNER.fullmatch(os.path.basename(root)) and root != top and not everyones(os.path.dirname(root)):
        deep = deep or os.path.basename(root).lower() == 'binaries'
        root = os.path.dirname(root)
    above = os.path.dirname(root)
    if deep and root != top and os.path.isdir(os.path.join(above, 'Engine')) and not everyones(above):     # Unreal: the engine lies beside the game
        root = above
    return root


def program_of(exe, root, sha):
    game = unity.mono_game(root, exe)
    said = facts(exe)
    version = f'Unity {game["version"]}' if game else said.get('productversion') or said.get('fileversion') or ''
    return {'path': os.path.relpath(os.path.realpath(exe), root).replace(os.sep, '/'), 'sha256': sha, 'version': clean(version) or 'its version is not told'}, bool(game)


def built(facts_of_it, exe, root, sha):
    """The recipe: `facts_of_it` and what making and trying the game need."""
    program, engine = program_of(exe, root, sha)
    recipe = {**facts_of_it, 'own': True, 'program': program, 'files': [] if everyones(root) else ['**'],
              # An engine that draws and loads by the Mac's own clock needs that one, and more time.
              'picture': {'at': 40000, 'options': ['--clock', 'real'], 'timeout': 180} if engine else {'at': 15000, 'timeout': 120}, 'exit_codes': [0]}
    if '/' in program['path']:
        recipe['start_in'] = os.path.dirname(program['path'])       # where Windows starts it
    return recipe


def write(exe, root, sha, name):
    """The recipe of a game that has none."""
    title, maker = named(exe, name)
    if NO_TITLE.fullmatch(title):       # two games that say nothing of themselves are two all the same
        title = f'{title} {sha[:4]}'
    recipe = {'id': id_of(title), 'title': title, 'maker': maker, 'about': 'Added from your own copy.', 'keys': [], 'known': NEW,
              'tint': TINTS[hashlib.sha256(title.encode()).digest()[0] % len(TINTS)]}
    if year := year_of(exe):
        recipe['year'] = year
    return built(recipe, exe, root, sha)


def once_more(recipe, exe, root, sha):
    """The recipe for another version of a game that has one, or for the same one of a game of its own. What names places in the program is
    left out: they lie elsewhere now."""
    kept = {key: recipe[key] for key in ('id', 'title', 'maker', 'year', 'about', 'tint', 'keys', 'download', 'higher_level_device') if key in recipe}
    return built({**kept, 'known': NEW if recipe.get('own') else f'This is another version than the one that Homeport was tried with ({recipe["program"]["version"]}).'}, exe, root, sha)


def find(place, wanted, name, known, ranked, digest, refused, Problem, strict=False):
    """(recipe, the game's folder, its program). `known` are the recipes that there are, `ranked` the programs in there. By its checksum a
    program is what a recipe was tried with; by its name another version of that; and else a game of its own. `strict`: only the first."""
    if not ranked:
        raise Problem('There is no Windows program (.exe) in there.')
    ranked, sums = [item for item in ranked if item[2] <= check_game.LARGEST], {}
    base = lambda path: os.path.basename(path).lower()
    for _, _, _, path in ranked:
        sums[path] = digest(path)
        for r in known:
            if r['program']['sha256'] == sums[path] and wanted in (None, r['id']) and not r.get('own'):
                root = os.path.abspath(path)
                for _ in range(r['program']['path'].count('/') + 1):
                    root = os.path.dirname(root)
                return r, root, path
    fit = lambda item: not check_game.DECOY.search(os.path.basename(item[1])) and not check_game.is_step(os.path.basename(item[1])) and not check_game.REDIST.search(item[1])
    games = [item for item in ranked if not any(item[0][:2]) and fit(item)]
    games = games or [item for item in ranked if not item[0][1] and fit(item) and not NO_GAME.fullmatch(os.path.basename(item[1]))]
    shown = [item[1] for item in (games or ranked)[:5]]
    holds = 'It holds ' + ', '.join(shown) + (f' and {len(games or ranked) - 5} more' if len(games or ranked) > 5 else '') + '.' if shown else ''
    if strict or not games:
        raise Problem('There is no game in there that Homeport can tell.', holds, show_report=True)

    def like(recipe, item):
        """Another version of that game: its program has the same name, one that says something, or it calls itself the same."""
        same = base(item[3]) == base(recipe['program']['path'])
        return same and (wanted or not NO_TITLE.fullmatch(os.path.splitext(base(item[3]))[0])) or slug(named(item[3], name)[0]) == slug(recipe['title'])
    for recipe in known:
        if wanted in (None, recipe['id']):
            if item := next((item for item in games if like(recipe, item)), None):
                root = root_of(item[3], place)
                return once_more(recipe, item[3], root, sums[item[3]]), root, item[3]
    if wanted:
        title = next((r['title'] for r in known if r['id'] == wanted), wanted)
        raise Problem(f'This is not {title}.', f'{holds} Add it on the Library page: then it gets a place of its own.')
    # Of programs that are as large and lie as near, the game is the one that the copy or its folder is called after: a bonus game may lie beside it.
    equal = [item for item in games if item[0] == games[0][0]]
    called = re.sub(r'[\W_]', '', f'{name} {os.path.basename(os.path.abspath(place))}'.lower())
    games.sort(key=lambda item: -len(word) if item in equal and len(word := re.sub(r'[\W_]', '', os.path.splitext(base(item[1]))[0])) > 2 and word in called else 0)
    # A small program that Homeport cannot convert may only start the game, which is the larger one.
    first = games[0]
    if len(games) > 1 and refused(first[3]):
        first = next((item for item in games[1:5] if item[2] > first[2] and not refused(item[3])), first)
    root = root_of(first[3], place)
    return write(first[3], root, sums[first[3]], name), root, first[3]


def first_words(why):
    """Of a warning only what the game did: what it wrote stays in the log."""
    return re.sub(r'^Preview warning: |\S.{0,90}? was built but did not start properly\. ', '', (why or '').splitlines()[0] if why else '').strip()


def told(recipe, shown, why=''):
    """What the trial showed, for the game's page."""
    start = recipe['known']
    end = 'In its trial run, out of sight, it started and showed this picture.' if shown else f'In its trial run, out of sight, it did not get as far as a picture. {first_words(why)}'.strip()
    return {**recipe, 'known': f'{start} {end} How far it plays shows when you play it.'}


def put(recipe, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + '.part', 'w', encoding='utf-8') as f:
        json.dump(recipe, f, ensure_ascii=False, indent=2)
    os.replace(path + '.part', path)


def folder(support):
    return os.path.join(support, FOLDER)


def keep(recipe, support):
    """The window shows the games that lie there. Another version of a game with a recipe has its place already."""
    if support and recipe.get('own') and recipe['id'].startswith(PREFIX):
        put(recipe, os.path.join(folder(support), recipe['id'] + '.json'))


def made(recipe, contents):
    """The recipe goes into the app too, so that it can come back from the Trash with it."""
    put(recipe, os.path.join(contents, 'Resources', INSIDE))


def keep_made(app, support):
    """The one in the finished app says what the trial showed."""
    path = os.path.join(app, 'Contents/Resources', INSIDE)
    if os.path.isfile(path):
        with open(path, encoding='utf-8') as f:
            keep(json.load(f), support)
