"""DLLs that a program loads while it runs and that no import list, and no name in the program, told of: it unpacks them itself, or
puts their names together from pieces too short to go by (convert/translate/named.py). The kit loads none that was not converted, but it keeps a copy of each and a line about it (see
convert/shared/found_dll.cpp). Homeport tries every new app once: what turns up in that trial is converted too, and then comes the next."""
import hashlib, os, re, shutil

from runtimes import microsoft
import own_libraries

LARGEST, MOST = 256 << 20, 32
ROUNDS = 3  # trials that may be followed by another conversion


def digest(path):
    whole = hashlib.sha256()
    with open(path, 'rb') as f:
        while part := f.read(1 << 20):
            whole.update(part)
    return whole.hexdigest()


def stem(path):
    return os.path.splitext(os.path.basename(path))[0].upper()


class Trials:
    def __init__(self, work, modules):
        self.microsofts = []     # those that turned up and that Homeport leaves alone
        self.folder, self.taken, self.seen = os.path.join(work, 'found'), {stem(m) for m in modules}, {digest(m) for m in modules}

    def new(self, home, program):
        """The DLLs that this trial could not load and none before, copied out under their own names."""
        return self.new_in(os.path.join(home, 'Library/Application Support', program, 'not converted'))

    def new_in(self, kept, leave=()):
        out = []
        try:
            with open(os.path.join(kept, 'list.txt'), encoding='utf-8', errors='replace') as f:
                lines = f.read().splitlines()[:MOST]
        except OSError:
            return out
        for line in lines:
            sha, _, where = line.partition(' ')
            if sha in leave:
                continue
            copy = os.path.join(kept, sha + '.dll')
            if sha in self.seen or not re.fullmatch('[0-9a-f]{64}', sha) or not os.path.isfile(copy) or os.path.getsize(copy) > LARGEST or digest(copy) != sha:
                continue
            self.seen.add(sha)
            name = os.path.basename(where)
            if microsoft.is_microsofts(copy, name):
                own = own_libraries.path_of(os.path.splitext(name)[0], lambda path: own_libraries.machine_of(path) == own_libraries.machine_of(copy))
                if own: out.append(own)
                elif microsoft.is_brought(os.path.splitext(name)[0]): self.microsofts.append(name.lower())
                continue
            if not name or name.startswith('.') or stem(name) in self.taken:  # the converter tells its DLLs apart by their names
                name = sha + '.dll'
            self.taken.add(stem(name))
            os.makedirs(os.path.join(self.folder, sha), exist_ok=True)
            out.append(shutil.copyfile(copy, os.path.join(self.folder, sha, name)))
        return out


def stopped_in(home, program):
    """The DLL in which the game stopped, as a list of its name, or an empty one."""
    try:
        with open(os.path.join(home, 'Library/Application Support', program, 'not converted/stopped.txt'), encoding='utf-8', errors='replace') as f:
            return [name for name in f.read(300).splitlines()[:1] if name and os.path.basename(name) == name and not name.startswith('-')]
    except OSError:
        return []


def lines_of(kept, name):
    try:
        with open(os.path.join(kept, name), encoding='utf-8', errors='replace') as f:
            return f.read().splitlines()
    except OSError:
        return []


class Starts:
    """Places in the program that a game came to and that the converter had not found. They ran step by step, which is slow. A place counts only
    when the program's file has the same bytes there: a program may write code while it runs, and a newer version has other code there."""
    def __init__(self, recipe, exe):
        self.recipe, self.exe, self.added = recipe, exe, []

    def new(self, kept):
        known, out = {int(s, 16) for s in self.recipe.get('starts', [])}, []
        for line in list(dict.fromkeys(lines_of(kept, 'starts.txt')))[:MOST]:
            match = re.fullmatch('(0x[0-9a-f]{1,8}) ([0-9a-f]{32})', line)
            if match and int(match[1], 16) not in known and self.code_at(int(match[1], 16)) == bytes.fromhex(match[2]):
                known.add(int(match[1], 16))
                out.append(match[1])
        return out

    def code_at(self, address):
        import own_games     # it knows where pefile lies
        own_games.facts(self.exe)
        try:
            import pefile
            with pefile.PE(self.exe, fast_load=True) as pe:
                return pe.get_data(address - (0 if pe.OPTIONAL_HEADER.Magic == 0x20b else pe.OPTIONAL_HEADER.ImageBase), 16)     # as --start counts
        except Exception:    # not a place in this program
            return b''

    def take(self, new):
        self.added = new
        if new:
            self.recipe['starts'] = [*self.recipe.get('starts', []), *new]
        return new

    def drop(self):
        """The conversion failed with the last ones."""
        if self.added:
            self.recipe['starts'] = self.recipe['starts'][:-len(self.added)]
            self.added = []
            if not self.recipe['starts']:
                del self.recipe['starts']


class Play:
    """What turned up while the player played: the same files as after a trial, in the player's own Application Support/<program>. Each making of
    the game takes them along. tried.txt has the lines that a making had, so that Homeport's window offers it only for new ones, and
    left-out.txt the DLLs that the game stopped in after they were taken: from then on it does without them, as before.
    `beside` are DLLs that lie with the game and may be taken along in the same way: a Unity game's plug-ins."""
    def __init__(self, support, program, beside=()):
        self.beside, self.kept, self.program = beside, os.path.join(support, program, 'not converted') if support else '', program
        self.lines = {name: lines_of(self.kept, name)[:MOST] for name in ('list.txt', 'programs.txt')} if support else {}
        self.left = set(lines_of(self.kept, 'left-out.txt'))
        tried, stopped = set(lines_of(self.kept, 'tried.txt')), {name.lower() for name in lines_of(self.kept, 'stopped.txt')[:1]}
        for line in self.lines.get('list.txt', []):
            sha, _, where = line.partition(' ')
            if line in tried and stopped & {os.path.basename(where).lower(), sha + '.dll'}:
                self.left.add(sha)

    def modules(self, work, modules, fits=lambda path: True):
        trials = Trials(os.path.join(work, 'play'), modules)
        beside = [path for path in self.beside if stem(path) not in trials.taken and digest(path) not in self.left and not microsoft.is_microsofts(path, os.path.basename(path))]
        trials.taken.update(map(stem, beside))
        trials.seen.update(map(digest, beside))
        return [path for path in [*beside, *(trials.new_in(self.kept, self.left) if self.kept else [])] if fits(path)]

    def convert(self, work, modules, fits, code, say, problem, starts=None):
        """code(modules) with what turned up, and without it when that fails, as the game did without so far: (what it made, the DLLs taken in)."""
        extra, reached = self.modules(work, modules, fits), starts.take(starts.new(self.kept)) if starts and self.kept else []
        if extra or reached:
            try:
                return code([*modules, *extra]), extra
            except problem as why:
                if starts:
                    starts.drop()
                say(warning=f'What turned up while playing, or lies beside the game, was not converted: {why} {why.detail}'.strip(), step='Reading the program', done=.1)
        return code(modules), []

    def programs(self):
        return asked_below(self.kept, os.path.join(os.path.dirname(self.kept), 'game')) if self.kept else []

    def done(self):
        """The new app is in its place."""
        if not any(self.lines.values()):
            return
        for name, lines in (('tried.txt', self.lines['list.txt'] + self.lines['programs.txt']), ('left-out.txt', sorted(self.left))):
            with open(os.path.join(self.kept, name), 'w', encoding='utf-8') as f:
                f.write(''.join(line + '\n' for line in lines))
        try:
            os.remove(os.path.join(self.kept, 'stopped.txt'))
        except OSError:
            pass


def programs_asked(home, program):
    """The programs of the game that it tried to start and that were not converted: [(role, path in its folder)]."""
    own = os.path.join(home, 'Library/Application Support', program)
    return asked_below(os.path.join(own, 'not converted'), os.path.join(own, 'game'))


def asked_below(kept, game):
    files, game = lines_of(kept, 'programs.txt')[:MOST], os.path.realpath(game)
    lines = [line.partition('\t') for line in files]
    asked = [(role, os.path.relpath(os.path.realpath(file), game)) for role, _, file in lines if role in ('part', 'helper') and file]
    return [(role, rel) for role, rel in asked if not rel.startswith('..')]


def until_all_is_there(work, program, modules, trial, again, refused=None, also=lambda programs: False, extra=(), starts=None):
    """trial() tries the new app. again(modules, without, words) converts it with other DLLs, and is
    false when that failed. also(programs) adds those programs of the game to it, and is false when it added none. A trial that lacked
    one may have ended well all the same: some games only say in a corner that something is missing. One of Microsoft's is not converted:
    when the game stops without it, refused(names) is the problem to raise. A DLL that the program does not
    import, and nobody asked for, may also be one that cannot work here, such as an anti-cheat: when the game stops in it, it goes.
    `extra` are more modules that are in it already and that nobody asked for. `starts` are the places that the converter had missed: for them
    alone it is converted once more and not again, as the game also works without."""
    trials, home, asked, without = Trials(work, modules), os.path.join(work, 'home'), {stem(m) for m in modules}, []
    first, modules = len(modules), [*modules, *extra]
    trials.taken.update(map(stem, extra))
    trials.seen.update(map(digest, extra))
    for left in range(ROUNDS, -1, -1):
        shutil.rmtree(home, ignore_errors=True)
        if os.path.exists(shot := os.path.join(work, 'picture.png')):
            os.remove(shot)  # of the trial before
        problem = None
        try:
            result = trial()
        except Exception as why:
            problem = why
        new = trials.new(home, program) if left else []
        bad = [n for n in stopped_in(home, program) if left and n not in without and stem(n) not in asked]
        more, less = [*modules, *new], [*without, *bad]
        words = 'Once more' + ''.join(f', {word} {", ".join(map(os.path.basename, some))}' for word, some in (('with', more[first:]), ('without', less)) if some)
        grown = also(programs) if left and (programs := programs_asked(home, program)) else False
        reached = starts.take(starts.new(os.path.join(home, 'Library/Application Support', program, 'not converted'))) if left and starts else []
        if (new or bad or reached) and (again(more, less, words) or reached and (starts.drop() or new or bad) and again(more, less, words)):
            modules, without = more, less
            starts = None if reached else starts
        elif grown:
            continue
        elif problem and trials.microsofts and refused:
            raise refused(sorted(set(trials.microsofts)))
        elif problem:
            raise problem
        else:
            return result
