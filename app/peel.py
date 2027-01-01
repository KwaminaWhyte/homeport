"""Unpacks a game that is still inside archives and installers, layer by layer, down to its loose folder.

    Peeler(work, say).peel(place) -> the folder with the loose game, inside `work`

Nothing from a package is run, ever. Each layer is recognised by its bytes and opened by a reader of its own
(peel_formats.py) or by one of the free tools in TOOLS. Those read bytes that nobody has checked, so confined.py shuts
them in: no network, no other program, no file of the person's but the package and what lies beside it, and writing only
into a new folder in `work`. Where that does not work, no tool is run. What they list is checked before, and what they
wrote is checked after: no way out of the folder, no links, no more files or bytes than Limits allows, enough room on
the disk. The copy that was given is only read.

A password is used only when a text file beside the archive gives it, the installer's own script holds it, or the
person gave it in `note`; it is used once and never printed. Anything that stands in the way is a Stop, which says
what the person can do.

What is opened is decided by the shape of the files and never by a game's name: see Peeler._next."""
import json, os, re, shutil, stat, struct, subprocess, tempfile, time, zipfile

import check_game, confined, terms
import peel_formats as formats
import peel_patch
import player_files

HERE = os.path.dirname(os.path.abspath(__file__))
PLACES = ('/opt/homebrew/bin', '/usr/local/bin', '/opt/local/bin', os.path.expanduser('~/.local/bin'), os.path.expanduser('~/go/bin'))    # the last two are pipx's and Go's
TOOLS = {   # name: (names of its program, how to get it)
    'unar': (('unar',), 'brew install unar'),
    'lsar': (('lsar',), 'brew install unar'),
    '7z': (('7z', '7zz'), 'brew install sevenzip'),
    'unshield': (('unshield',), 'brew install unshield'),
    'innoextract': (('innoextract',), 'brew install innoextract'),
    'sfextract': (('sfextract',), 'brew install pipx && pipx install sfextract'),
    'go-unarc': (('go-unarc', 'unarc'), 'brew install go && go install github.com/n0madic/go-unarc/cmd/unarc@latest'),
    'farc': (('farc',), 'brew install rust && cargo install --git https://github.com/Enn3Developer/farc'),
}
BROKEN = (formats.FormatError, ValueError, IndexError, struct.error)     # what the readers say about a broken file
INNO_FAILED = re.compile(r'(?im)^\W*(?:(?:warning|error): )?(?:encrypted setup|encryption header|decryption not|incorrect password|(?:output |setup loader )?checksum mismatch'
                         r'|unexpected output file size|incomplete multi-part|unexpected slice)')     # innoextract goes on after these, and may end as if all were well

ARCHIVES = ('rar4', 'rar5', 'lha', '7z', '7zsfx', 'rarsfx', 'zip', 'cab', 'advinst', 'msi')
INSTALLERS = ('inno', 'innonew', 'setupfactory', 'nsis', 'iso', 'installshield', 'installshield_cab')
WITH_UNAR = ('rar4', 'rar5', 'lha', 'rarsfx', 'installshield')
SPARE = re.compile(r'(?i)(?:^|[^a-z])(?:optional|bonus)(?:[^a-z]|$)')    # an archive that the game does without, by its own name: a soundtrack
MAY_HOLD = ('.exe', '.bin', '.dat', '.msi', '.iso', '.img', '.tmp', '')     # a program or disc image, whatever it says
NOT_THE_GAME = re.compile(r'(?i)^(?:_?commonredist|_?redist(?:ributables?)?|support|prerequisites?|directx|dotnet.*|vcredist.*)$')
STEP = re.compile(r'(?i)^step\s*(\d+)')
PACKAGES = ('.rar', '.zip', '.7z', '.exe', '.bat', '.cmd', '.vbs')
PART = re.compile(r'(?i)\.part0*(\d+)\.rar$')
LEAST_MEMORY = 512 << 20    # no tool may be given less


def most_memory():
    """The largest limit that may be set for a tool: all of this Mac's memory, and 64 GB at most."""
    return max(LEAST_MEMORY, min(64 << 30, os.sysconf('SC_PAGE_SIZE') * os.sysconf('SC_PHYS_PAGES')))


def usual_memory():
    """What a tool may take when the player set nothing: a quarter of this Mac's memory in whole GB, or 4 GB where that is less, and never more than half.
    Large repacks need 2 to 3 GB. As window/Workload.swift has it."""
    whole = most_memory()
    return max(LEAST_MEMORY, min(max((whole >> 32) << 30, 4 << 30), whole // 2))


def tool_memory():
    """What a tool may take. HOMEPORT_PEEL_MEMORY sets it in MB: it is the player's setting, see window/Workload.swift."""
    try:
        return max(LEAST_MEMORY, min(most_memory() >> 20, int(os.environ['HOMEPORT_PEEL_MEMORY'])) << 20)
    except (KeyError, ValueError):
        return usual_memory()


class Limits:
    files, bytes = 100000, 64 << 30     # of one layer
    depth = 12                          # layers in one another
    spare = 1 << 30                     # bytes that stay free on the disk
    seconds, speed = 600, 2 << 20       # a tool may take this long, and a second more for each `speed` bytes

    def __init__(self, **other):
        self.memory = tool_memory()
        for name, value in other.items():
            setattr(self, name, value)


class Stop(Exception):
    """Why the chain ends before the game is loose. `why`: tool, password, room, size, memory, unsafe, slow, damaged, shape."""

    def __init__(self, why, text, detail=''):
        super().__init__(text)
        self.why, self.detail = why, detail

    def explain(self, report, trail):
        """Put it into check_game's report, for the person to read before the general advice."""
        advice = report['advice']
        words = [f'Homeport tried to unpack it and stopped: {self} {"" if self.detail in advice else self.detail}'.strip()]
        if trail:
            words.append('Until then: ' + ' '.join(trail))
        at = 1 if advice and advice[0].startswith('Do not run') else 0
        advice[at:at] = words


def size_words(size):
    return f'{size / (1 << 30):.1f} GB' if size >= 1 << 30 else f'{max(size >> 20, 1)} MB'


def inside(name):
    """Whether a name in an archive stays in the folder it is unpacked to, on a Mac or on Windows."""
    name = name.replace('\\', '/')
    return bool(name) and '\0' not in name and not re.match(r'/|[A-Za-z]:', name) and '..' not in name.split('/')


def find_tool(name):
    """A tool's full path, or None. Never by the person's PATH. HOMEPORT_PEEL_TOOLS replaces the usual folders."""
    chosen = os.environ.get('HOMEPORT_TOOL_' + name.upper().replace('-', '_'))
    if chosen:
        return chosen if os.path.isfile(chosen) and os.access(chosen, os.X_OK) else None
    only = os.environ.get('HOMEPORT_PEEL_TOOLS')
    folders = [p for p in os.environ.get('HOMEPORT_TOOLS', '').split(os.pathsep) if p] + [os.path.join(HERE, 'tools')]
    for folder in only.split(os.pathsep) if only is not None else folders + list(PLACES):
        for program in TOOLS[name][0]:
            path = os.path.join(folder, program)
            if folder and os.path.isfile(path) and os.access(path, os.X_OK):
                return path
    return None


# -- What a file is ------------------------------------------------------------------------------------------------

class Item:
    def __init__(self, path, rel, size, kind):
        self.path, self.rel, self.size, self.kind = path, rel, size, kind
        self.name = os.path.basename(rel)


def kind_of(name, head, rest):
    """check_game's key for a layer, 'zip', 'exe' for a plain program, or None. `rest()` gives (first 3 MB, last 64 KB)."""
    ext = os.path.splitext(name)[1].lower()
    if head[:4] == b'PK\x03\x04' and ext in ('.zip', ''):   # games keep their own data in this format too
        return 'zip'
    if head[:2] == b'MZ':
        if ext not in MAY_HOLD:
            return None
        return check_game.magic_of(*rest()) or ('exe' if check_game.program_kind(rest()[0]) == 'exe' else None)
    if head.startswith(check_game.COMPOUND):
        return check_game.magic_of(*rest())
    if head.startswith(b'ArC\x01'):
        return check_game.magic_of(*rest())
    if ext in MAY_HOLD and not any(head):  # a disc image starts with 32 KB of nothing
        return check_game.magic_of(rest()[0])
    return check_game.magic_of(head)


def wanted(rel):
    """Not a tool that a package brings along: a decoy, a runtime installer, an unpacker, an uninstaller."""
    *folders, name = rel.replace('\\', '/').split('/')
    stem, ext = os.path.splitext(name)
    helper = ext.lower() == '.exe' and re.fullmatch(check_game.HELPERS, stem.lower())
    return not (helper or check_game.DECOY.search(name) or check_game.UNPACKER.match(name) or name.startswith('._') or any(NOT_THE_GAME.match(f) for f in folders))


def items_in(place):
    """The layers and programs in a folder, a .zip or a single file, those nearest the top first."""
    out = []
    if os.path.isdir(place):
        files = sorted(check_game.listing(place), key=lambda f: (f[0].count('/'), f[0].lower()))[:20000]
        for rel, size in files:
            path = os.path.join(place, rel)
            if wanted(rel) and size > 3:
                try:
                    kind = kind_of(rel, open_head(path), lambda: check_game.probe_file(path))
                except OSError:
                    continue
                if kind:
                    out.append(Item(path, rel, size, kind))
    elif os.path.isfile(place):
        name = os.path.basename(place)
        kind = kind_of(name, open_head(place), lambda: check_game.probe_file(place)) if wanted(name) else None
        if kind:
            out.append(Item(place, name, os.path.getsize(place), kind))
    return out


def loose(items):
    """The programs that can be the game itself. Not those on an installer's disc: the game is in the cabinets there."""
    discs = [os.path.dirname(i.rel) for i in items if i.kind == 'installshield_cab' and i.name.lower() == 'data1.cab']
    return [i for i in items if i.kind == 'exe' and i.name.lower().endswith('.exe') and not check_game.wrapper_reason(i.name)
            and not any(not disc or i.rel.startswith(disc + '/') for disc in discs)]


def packed(place):
    """Whether there are layers to open and no loose game in there, or one that is not finished. Looks into a .zip without unpacking it."""
    if os.path.isfile(place) and zipfile.is_zipfile(place) and not place.lower().endswith('.exe'):
        items = []
        with zipfile.ZipFile(place) as z:
            for info in sorted(z.infolist()[:20000], key=lambda i: i.filename.count('/')):
                if wanted(info.filename) and not info.is_dir():
                    probe = [None]

                    def rest():
                        probe[0] = probe[0] or check_game.zip_probe(z, info)
                        return probe[0]
                    try:
                        with z.open(info) as f:
                            head = f.read(16)
                    except (OSError, RuntimeError, NotImplementedError, zipfile.BadZipFile):
                        head = b''
                    kind = kind_of(info.filename, head, rest)
                    if kind:
                        items.append(Item(place, info.filename, info.file_size, kind))
    else:
        items = items_in(place)
        if os.path.isdir(place) and peel_patch.pairs(place):    # the last step of its installer is missing
            return True
    return not loose(items) and any(i.kind != 'exe' or not i.name.lower().endswith('.exe') for i in items)


# -- The chain -----------------------------------------------------------------------------------------------------

class Peeler:
    def __init__(self, work, say=lambda **what: None, note=None, limits=None, active=None):
        """`say` hears each step, `note` is the text (bytes) the person gave, `active` holds the running tool so that
        whoever stops Homeport can end it."""
        self.work, self.say, self.note, self.limits = os.path.realpath(work), say, note, limits or Limits()
        self.active = active if active is not None else set()
        self.trail = []             # what was opened, in words
        self.counter, self.secrets = 0, set()
        self.temporary = self.folder('temporary')

    def folder(self, name):
        self.counter += 1
        path = os.path.join(self.work, f'{self.counter}-{name}')
        os.makedirs(path)
        return path

    def peel(self, place):
        """The folder of the loose game. Its programs are not told apart here: that is for find_game."""
        place = self.given = os.path.abspath(place)     # the tools run in a folder of their own
        outer = []      # the places already opened: FreeArc volumes may lie beside an outer layer
        for _ in range(self.limits.depth):
            items = items_in(place)
            done, place = self._next(place, items, outer)
            if done:
                return self._patched(place)
        raise Stop('shape', 'It has too many layers in one another.')

    def _next(self, place, items, outer):
        """Open the one layer that leads to the game: (whether the game is loose now, the new place)."""
        volumes = [i for i in items if i.kind in ('freearc', 'freearc_fitgirl')]
        installers = [i for i in items if i.kind in INSTALLERS]
        archives = [i for i in items if i.kind in ARCHIVES]
        renamed = [i for i in items if i.kind == 'exe' and not i.name.lower().endswith('.exe')]
        games = loose(items)
        if any(i.kind == 'installshield_cab' for i in installers):  # its first cabinet leads to the others
            installers = sorted((i for i in installers if i.kind == 'installshield_cab'), key=lambda i: (i.rel.count('/'), i.name.lower()))[:1]
        if games and not volumes:
            return True, place
        if games:  # volumes beside the program hold its data
            return True, self._volumes(volumes, self._own(place), {})
        outer.append(place)
        if installers:
            item = self._one(installers)
            return self._inno(item, outer) if item.kind in ('inno', 'innonew') else (False, self._open(item))
        if renamed:
            return True, self._rename(place, self._one(renamed))
        if archives:
            return False, self._open(self._chosen(archives))
        if volumes:
            return True, self._volumes(volumes, self.folder('game'), {})
        if closed := [i for i in items if i.kind in check_game.CLOSED]:
            raise Stop('shape', f'{closed[0].name} is {check_game.FORMATS[closed[0].kind][1]}, and Homeport has no tool that opens it.', check_game.OPEN['installer'])
        raise Stop('shape', 'Homeport found no game in what it unpacked.' if self.trail else 'There is nothing in here that Homeport can unpack.')

    def _patched(self, place):
        """What an installer does when all is unpacked: a file and its difference become a new file, often one more archive (peel_patch.py)."""
        if not peel_patch.pairs(place):
            return place
        place = self._own(place)
        for old, diff, size in peel_patch.pairs(place):
            item = Item(diff, os.path.relpath(diff, place), os.path.getsize(diff), None)
            self._step(item)
            if size > self.limits.bytes:
                raise Stop('size', f'{item.name} is too large to be a game that Homeport can make.')
            self._room(item, size)
            new = os.path.join(self.temporary, 'patched')
            try:
                peel_patch.apply(old, diff, new)
            except peel_patch.PatchError as why:
                raise Stop('damaged', f'{item.name} is damaged, or Homeport cannot read it.', f'It changes another file of the game, and {why}.')
            os.replace(new, old)
            os.unlink(diff)
            if (kind := kind_of(old, open_head(old), lambda: check_game.probe_file(old))) in ('freearc', 'freearc_fitgirl'):
                self._volume(Item(old, os.path.relpath(old, place), size, kind), os.path.dirname(old), {}, {})     # and then it is gone
        return place

    def _one(self, items):
        top = min(i.rel.count('/') for i in items)
        items = [i for i in items if i.rel.count('/') == top]
        if len(items) > 1:
            raise Stop('shape', 'There are several packages in it, and Homeport cannot tell which one is the game.',
                       'Add the right one by itself: ' + ', '.join(i.name for i in items[:6]) + '.')
        return items[0]

    def _chosen(self, archives):
        """In numbered steps the last archive holds the game: those before it prepare Windows for it."""
        archives = [i for i in archives if not (PART.search(i.name) and int(PART.search(i.name).group(1)) > 1)]
        steps = [(int(STEP.match(i.name).group(1)), i) for i in archives if STEP.match(i.name)]
        if steps:
            last = max(number for number, _ in steps)
            archives = [i for number, i in steps if number == last]
        return self._one(archives)

    # -- One layer --

    def _open(self, item):
        terms.before(item)
        self._step(item)
        out = self.folder('layer')
        if item.kind == 'zip':
            self._unzip(item, out)
        elif item.kind == 'advinst':
            self._advinst(item, out)
        elif item.kind == 'installshield_cab':
            self._installshield(item, out)
        elif item.kind == 'setupfactory':
            self._run('sfextract', [item.path, '-o', out], out, item)
        else:
            self._archive(item, out)
        self.settle(out, item)
        if item.kind == 'msi':
            self._msi_names(item, out)
        self._done(item)
        for name in ('%AppFolder%', '$INSTDIR'):    # Setup Factory and NSIS: the game's own folder
            if os.path.isdir(os.path.join(out, name)):
                return os.path.join(out, name)
        return out

    def _installshield(self, item, out):
        """The groups of files that the disc's header names for the game's folder, each into its place, with the files
        that lie on the disc outside the cabinets. unshield finds the header and the other cabinets by itself."""
        disc = os.path.dirname(item.path)
        header = os.path.splitext(item.path)[0] + '.hdr'
        try:
            groups = formats.in_one_language(formats.installshield_groups(header if os.path.isfile(header) else item.path))
        except BROKEN:
            groups = []
        if not any(g['packed'] or g['loose'] for g in groups):
            raise Stop('shape', f'Homeport cannot tell from {item.name} which folders the game has.', 'It is an InstallShield disc of a kind that Homeport does not know yet.')
        self.check_names([(f"{g['target']}/{name}".lstrip('/'), size, False) for g in groups for name, size in g['packed']], item)
        for group in groups:
            if not group['packed']:
                continue
            part = self.folder('group')
            self._run('unshield', ['-g', group['name'], '-d', part, 'x', item.path], part, item, sum(size for _, size in group['packed']))
            self.settle(part, item)
            for folder in sorted(os.listdir(part)):     # one, called after the group
                self._merge(os.path.join(part, folder), os.path.join(out, group['target']))
        beside = {rel.lower(): rel for rel, _ in check_game.listing(disc)}
        wanted_files = [(f"{g['target']}/{name}".lstrip('/'), beside.get(place.lower()), size) for g in groups for name, place, size in g['loose']]
        self.check_names([(name, size, False) for name, _, size in wanted_files], item, copying=os.stat(disc).st_dev == os.stat(out).st_dev)
        batches, missing = {}, []
        for name, rel, _ in wanted_files:
            batches.setdefault(os.path.dirname(name), []).append(os.path.join(disc, rel)) if rel else missing.append(name)
        for folder, paths in batches.items():
            os.makedirs(os.path.join(out, folder), exist_ok=True)
            for i in range(0, len(paths), 200):
                subprocess.run(['/bin/cp', '-c', *paths[i:i + 200], os.path.join(out, folder) + '/'], check=True, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL)
        if missing:
            self.trail.append(f'{len(missing)} files that belong to the game are not on this disc, such as {missing[0]}.')

    def _step(self, item):
        self.say(step=f'Unpacking {item.name}', done=round(.02 + .03 * self.counter / (self.counter + 4), 3))

    def _done(self, item):
        words = check_game.FORMATS[item.kind][1] if item.kind in check_game.FORMATS else 'a .zip'
        self.trail.append(f'{item.name} ({words}) was opened.')
        if item.path.startswith(self.work + os.sep) and os.path.isfile(item.path):
            os.remove(item.path)    # our own copy, no longer needed

    def _damaged(self, item, said=''):
        return Stop('damaged', f'{item.name} could not be opened. It may be damaged or not complete.', self.clean(said))

    def _unzip(self, item, out):
        """Without a tool, and without the tools that switch off protection: they never reach the disk."""
        try:
            with zipfile.ZipFile(item.path) as z:
                infos = [i for i in z.infolist() if not i.is_dir()]
                if any(i.flag_bits & 1 or i.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED, zipfile.ZIP_BZIP2, zipfile.ZIP_LZMA) for i in infos):
                    return self._archive(item, out)
                self.check_names([(i.filename, i.file_size, stat.S_ISLNK(i.external_attr >> 16)) for i in infos], item)
                for info in infos:
                    rel = info.filename.replace('\\', '/')
                    if check_game.DECOY.search(os.path.basename(rel)):
                        continue
                    target = os.path.join(out, *[p for p in rel.split('/') if p not in ('', '.')])
                    os.makedirs(os.path.dirname(target), exist_ok=True)
                    with z.open(info) as f, open(target, 'xb') as to:   # never more than its stated size
                        shutil.copyfileobj(f, to, 1 << 20)
        except (zipfile.BadZipFile, EOFError, RuntimeError, NotImplementedError, FileExistsError, NotADirectoryError, ValueError) as error:
            raise self._damaged(item, str(error))

    def _archive(self, item, out):
        """With 7z, or with unar where that knows more. Listed first, with a password only when it asks for one."""
        tool = self._either(('unar', '7z') if item.kind in WITH_UNAR else ('7z', 'unar'), item)
        files, locked = self._list(tool, item, None)
        password = None
        if locked:
            password = self._password(item)
            files, locked = self._list(tool, item, password)
            if files is None:
                raise self._wrong(item)
        if not files:
            raise self._damaged(item)
        self.check_names(files, item)
        if tool == '7z':
            options = ['x', '-y', '-bd', '-bso0', '-p' + (password or ''), '-o' + out, '--', item.path]
        else:
            options = ['-D', '-nr', '-f', '-k', 'skip', *(['-p', password] if password else []), '-o', out, item.path]
        self._run(tool, options, out, item, sum(size for _, size, _ in files), password)

    def _list(self, tool, item, password):
        """([(name, size, is a link)] or None when it cannot be read, whether it wants a password)."""
        if tool == '7z':
            code, said = self._start('7z', ['l', '-slt', '-ba', '-p' + (password or ''), '--', item.path], None, item)
            if re.search(r'(?i)encrypted archive|wrong password', said):
                return None, True
            files, now = [], None
            for line in said.splitlines():
                key, sign, value = line.partition(' = ')
                if not sign:
                    continue
                if key == 'Path':
                    now = {'Path': value}
                    files.append(now)
                elif now is not None:
                    now[key] = value
            if code and not files:
                raise self._damaged(item, said)
            locked = any(f.get('Encrypted') == '+' for f in files)
            return [(f['Path'], int(f.get('Size') or 0) if (f.get('Size') or '0').isdigit() else 0,
                     bool(f.get('Symbolic Link')) or bool(re.search(r'(?:^|\s)l[r-][w-]', f.get('Mode', '') + ' ' + f.get('Attributes', '')))) for f in files], locked
        code, said = self._start('lsar', ['-j', *(['-p', password] if password else []), item.path], None, item)
        if re.search(r'(?i)requires a password', said):
            return None, True
        try:
            data = json.loads(said[said.index('{'):])
        except ValueError:
            raise self._damaged(item, said)
        entries = data.get('lsarContents') or []
        if data.get('lsarError') and not entries:
            if password:
                return None, True
            raise self._damaged(item)
        locked = bool((data.get('lsarProperties') or {}).get('XADIsEncrypted')) or any(e.get('XADIsEncrypted') for e in entries)
        return [(str(e.get('XADFileName', '')), int(e.get('XADFileSize') or 0), bool(e.get('XADIsLink'))) for e in entries], locked

    def _advinst(self, item, out):
        """Of the files it carries, the archive with a Windows Installer package in it. The others are tools it brings along."""
        try:
            entries = [e for e in formats.advinst_entries(item.path) if not check_game.DECOY.search(e['name'])]
            self.check_names([(e['name'], e['size'], False) for e in entries], item)
            carried = []
            for entry in entries:
                path = os.path.join(out, entry['name'])
                formats.advinst_extract(item.path, entry, path)
                carried.append(Item(path, entry['name'], entry['size'], kind_of('', open_head(path), lambda: check_game.probe_file(path))))
        except (*BROKEN, FileExistsError) as error:
            raise self._damaged(item, str(error))
        packages = [c for c in carried if c.kind == 'msi']
        if not packages:
            for c in carried:
                if c.kind == '7z':
                    files, locked = self._list(self._either(('7z', 'unar'), c), c, None)
                    if files and any(name.lower().endswith('.msi') for name, _, _ in files):
                        packages.append(c)
        if len(packages) != 1:
            raise Stop('shape', f'Homeport cannot tell what {item.name} installs.', 'It holds ' + ', '.join(c.name for c in carried[:6]) + '.')
        for c in carried:
            if c is not packages[0]:
                os.remove(c.path)

    def _msi_names(self, item, out):
        """7z leaves the files of a package under their keys. Its tables have their real names and folders."""
        try:
            paths, cabinets = formats.msi_paths(item.path), formats.msi_cabinets(item.path)
        except BROKEN as error:
            raise self._damaged(item, str(error))
        for folder in (out, os.path.dirname(os.path.abspath(item.path))):   # when 7z left its cabinets whole, or they lie beside it
            for name in sorted(os.listdir(folder)):
                path = os.path.join(folder, name)
                if name.lower() in cabinets and name not in paths and os.path.isfile(path) and open_head(path)[:4] == b'MSCF':
                    self._archive(Item(path, name, os.path.getsize(path), 'cab'), out)
                    if folder == out:
                        os.remove(path)
        self.settle(out, item)
        for key, rel in paths.items():
            path, target = os.path.join(out, key), os.path.join(out, 'files', *rel.split('/'))
            if inside(key) and inside(rel) and os.path.isfile(path) and not os.path.lexists(target):
                os.makedirs(os.path.dirname(target), exist_ok=True)
                os.rename(path, target)

    def _inno(self, item, outer):
        """The files that the installer holds itself, then the FreeArc volumes beside it that its script unpacks."""
        terms.before(item)
        self._step(item)
        try:
            script, steps = formats.inno_script(item.path), formats.inno_unpacks(item.path)
        except BROKEN:
            script, steps = b'', []
        out = self.folder('layer')
        options = ['--silent', '--no-extract-unknown', '--exclude-temp']
        code, said = self._start('innoextract', ['--list', '--list-sizes', *options, item.path], None, item)
        if code and 'Unexpected setup data version' in said:    # one it was not made for, which it can often read all the same
            options.remove('--no-extract-unknown')
            code, said = self._start('innoextract', ['--list', '--list-sizes', *options, item.path], None, item)
        if 'cannot decrypt' in said:
            raise Stop('shape', f'{item.name} is locked in the way that Inno Setup has had since version 6.5, and no free tool opens that yet.',
                       'Install it on a Windows PC and add the folder it makes.')
        if not code:
            files = [(name, int(size), False) for size, name in re.findall(r'(?m)^(\d+) (.+)$', said)]
            self.check_names(files, item)
            size = sum(size for _, size, _ in files)

            def missing():      # version 1.9 passes over what it cannot unlock, and says nothing
                return [name for name, _, _ in files if not os.path.lexists(os.path.join(out, name))]
            code, said = self._start('innoextract', [*options, '-d', out, item.path], out, item, None, size)
            if missing() and (not code or '--password' in said):
                password, out = self._password(item), self.folder('layer')
                code, said = self._start('innoextract', [*options, '--password-file', '-', '-d', out, item.path], out, item, password, size)
                if code or missing() or INNO_FAILED.search(said):
                    raise self._wrong(item)
            if not code and (missing() or INNO_FAILED.search(said)):
                raise self._damaged(item, said)
        if code and item.kind == 'innonew':     # version 1.9 knows none of them, and none knows how these are locked
            raise Stop('shape', f'This innoextract cannot open {item.name}, an Inno Setup installer of a new kind.',
                       'It needs a version after 1.9, such as the one that comes with Homeport. One with a password no free tool opens yet: install it on a Windows PC and add the folder it makes.')
        if code and script:
            raise Stop('shape', f'The free tool innoextract cannot open {item.name}, though it is an Inno Setup installer.',
                       'Whoever made it seems to have changed how it starts, so that such tools cannot read it.')
        if code:
            raise self._damaged(item, said)
        self.settle(out, item, empty=True)
        self._done(item)
        app = os.path.join(out, 'app')
        os.makedirs(app, exist_ok=True)
        volumes = []
        for place in reversed(outer):   # the nearest ones
            if os.path.isdir(place):
                volumes = [i for i in items_in(place) if i.kind in ('freearc', 'freearc_fitgirl')]
            elif place == item.path:    # an installer added by itself
                beside = os.path.dirname(os.path.abspath(place))
                paths = [os.path.join(beside, n) for n in sorted(os.listdir(beside))]
                volumes = [Item(p, os.path.basename(p), os.path.getsize(p), 'freearc') for p in paths if os.path.isfile(p) and open_head(p)[:4] == b'ArC\x01']
            if volumes:
                break
        if volumes or any(files for _, _, files in os.walk(app)):
            self._for_the_player(steps, out, app)
        if volumes:
            plan = formats.script_plan(formats.script_strings(script), [v.name for v in volumes])
            return True, self._volumes(volumes, app, plan)
        if any(files for _, _, files in os.walk(app)):
            return False, app
        return False, out

    def _for_the_player(self, steps, out, app):
        """What the installer would put into the player's own folders. An archive of the game's that cannot be read stays what it is."""
        unpacked = []
        for archive, kind, below in steps:
            path = os.path.join(app, *archive.replace('\\', '/').split('/'))
            if not inside(archive) or (below and not inside(below)) or not os.path.isfile(path):
                continue
            inner = Item(path, archive, os.path.getsize(path), kind_of(os.path.basename(path), open_head(path), lambda: check_game.probe_file(path)))
            if inner.kind not in ('zip', '7z'):
                continue
            place = self.folder('player')
            try:
                (self._unzip if inner.kind == 'zip' else self._archive)(inner, place)
                self.settle(place, inner, empty=True)
            except (Stop, zipfile.BadZipFile):
                continue
            unpacked.append((place, kind, below))
        player_files.gather(out, app, unpacked)

    def _volumes(self, volumes, game, plan):
        """FreeArc archives, each into the folder that the installer's script names for it, in the script's order."""
        places = plan.get('places', {})
        unsure = [v.name for v in volumes if v.name.lower() in plan.get('unsure', []) and not SPARE.search(v.name)]
        if unsure:
            raise Stop('shape', 'The installer puts some archives into folders of their own, and Homeport cannot tell which ones.',
                       'These are not clear: ' + ', '.join(unsure[:6]) + '.')
        order = list(places)
        ordered = sorted(volumes, key=lambda v: (order.index(v.name.lower()) if v.name.lower() in order else len(order), v.name.lower()))
        spare = [v for v in ordered if SPARE.search(v.name)]
        for v in ordered:
            if v in spare and len(spare) < len(ordered):
                try:
                    self._volume(v, game, places, plan)
                except Stop as why:
                    if why.why not in ('shape', 'damaged', 'password'):
                        raise
                    self.say(warning=f'The game was unpacked without {v.name}, which it calls an extra. {why}')
            else:
                self._volume(v, game, places, plan)
        return game

    def _volume(self, v, game, places, plan):
        """One of them. Nothing of it is in the game's folder when it cannot be opened."""
        self._step(v)
        poly = formats.freearc_crc_poly(v.path)
        other = ['--crc-poly', hex(formats.FREARC_CRC_POLYS[poly])] if poly not in (None, 'ieee') else None # go-unarc knows only the usual checksum
        if other:
            files = self._farc_list(v, other)
            password = None
        else:
            password = self._password(v, plan.get('password') or plan.get('passwords', {}).get(v.name.lower())) if formats.freearc_encrypted(v.path) else None
            files = self._arc_list(v, password)
        for place in places.get(v.name.lower(), ['']):
            out = self.folder('volume')
            self.check_names(files, v)
            if other:
                program = find_tool('farc')
                if not program:
                    raise self._missing('farc', v)
                options = [*other, '--plugin-dir', os.path.dirname(os.path.realpath(program)), 'extract', '--verify-crc', '--ram-limit-mb', '16', '-o', out, '--', v.path]
                self._run('farc', options, out, v, sum(size for _, size, _ in files))
            else:
                self._run('go-unarc', ['x', '-o+', '--noarcext', '-dp' + out, '--', v.path], out, v, sum(size for _, size, _ in files), password)
            self.settle(out, v)
            self._merge(out, os.path.join(game, *place.split('/')) if place else game)
        self._done(v)

    def _arc_list(self, item, password):
        code, said = self._start('go-unarc', ['l', '--noarcext', '--', item.path], None, item, password)
        if code:
            raise self._refused(item, said, bool(password))
        found = re.findall(r'(?m)^\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\s+(\d+)[ *](.+)$', said)
        if not found:
            raise self._damaged(item, said)
        return [(name, int(size), False) for size, name in found]

    def _farc_list(self, item, other):
        program = find_tool('farc')
        if not program:
            raise self._missing('farc', item)
        code, said = self._start('farc', ['--json', *other, '--plugin-dir', os.path.dirname(os.path.realpath(program)), 'list', item.path], None, item)
        if code:
            raise self._refused(item, said, False, 'farc')
        try:
            data = json.loads(said[said.index('{'):])
            return [(str(e['path']), int(e['size']), False) for e in data['entries'] if not e.get('is_dir')]
        except (ValueError, KeyError, TypeError):
            raise self._damaged(item, said)

    def _merge(self, source, target):
        """A later archive's file takes the place of an earlier one's, as when the installer unpacks them."""
        for folder, _, names in os.walk(source):
            to = os.path.normpath(os.path.join(target, os.path.relpath(folder, source)))
            try:
                os.makedirs(to, exist_ok=True)
                for name in names:
                    os.replace(os.path.join(folder, name), os.path.join(to, name))
            except (FileExistsError, IsADirectoryError, NotADirectoryError):
                raise Stop('damaged', 'Two of its archives do not fit together.', f'One has a file and one a folder called {os.path.relpath(to, target)}.')
        shutil.rmtree(source)

    def _own(self, place):
        """The place itself when it is ours, else a copy of it: the person's folder is never changed."""
        if os.path.realpath(place).startswith(self.work + os.sep):
            return place
        out = self.folder('game')
        self.check_names([(rel, size, False) for rel, size in check_game.listing(place)], Item(place, os.path.basename(place), 0, None),
                         copying=os.stat(place).st_dev == os.stat(out).st_dev)     # a clone takes no room
        subprocess.run(['/bin/cp', '-cR', place + '/.' if os.path.isdir(place) else place, out], check=True, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL)
        self.settle(out, Item(place, os.path.basename(place), 0, None))     # a link in it could lead what is added later elsewhere
        return out

    def _rename(self, place, item):
        """A plain program with a data file's name, which a package's script would rename. It says its own name, or a
        text file of one line beside it does."""
        name = formats.original_name(item.path)
        for beside in sorted(os.listdir(os.path.dirname(item.path))) if not name else ():
            path = os.path.join(os.path.dirname(item.path), beside)
            if beside.lower().endswith('.txt') and os.path.isfile(path) and os.path.getsize(path) < 200:
                with open(path, 'rb') as f:
                    line = formats.decode_text(f.read()).strip()
                if re.fullmatch(r'(?i)[^\\/:*?"<>|\x00-\x1f]{1,100}\.exe', line):
                    name = line
        name = name or os.path.splitext(item.name)[0] + '.exe'
        root = self._own(place)
        path = os.path.join(root, item.rel)
        target = os.path.join(os.path.dirname(path), name)
        if not os.path.lexists(target):
            os.rename(path, target)
            self.trail.append(f'{item.name} is the program {name}.')
        for beside in os.listdir(os.path.dirname(target)):      # the package's other steps are not part of the game
            path = os.path.join(os.path.dirname(target), beside)
            if path != target and os.path.isfile(path) and (check_game.is_step(beside) or check_game.UNPACKER.match(beside)
                                                            or check_game.DECOY.search(beside) and beside.lower().endswith(PACKAGES)):
                os.remove(path)
        return root

    # -- Passwords --

    def _password(self, item, script=None):
        """The one password to use: the person's note, then a line for this very archive, the script, the text beside it."""
        top = self.given if os.path.isdir(self.given) else os.path.dirname(self.given)
        beside = os.path.dirname(os.path.abspath(item.path))
        mine = [formats.password_in('password.txt', self.note, item.name)] if self.note is not None else []
        given = mine[0][1] if mine else []
        exact, notes, others = [own for own, _ in mine if own], [], []
        for folder in dict.fromkeys((beside, top)):
            for name in sorted(os.listdir(folder)):
                path, note = os.path.join(folder, name), name.lower().startswith('pass')
                if not check_game.is_readme(name) or not os.path.isfile(path) or os.path.getsize(path) > 1 << 20:
                    continue
                if not note and (folder != beside or folder == os.path.dirname(self.given)):
                    continue    # a readme somewhere near is about something else
                with open(path, 'rb') as f:
                    own, words = formats.password_in(name, f.read(65536), item.name)
                exact += [own] if own else []
                if folder == beside:
                    (notes if note else others).extend(words)
        choice = exact[:1] or given or ([script] if script else []) or notes or others
        if len(set(choice)) > 1:
            raise Stop('password', f'{item.name} has a password, and the text files beside it give more than one.', self._how(item))
        if not choice:
            raise Stop('password', f'{item.name} has a password that Homeport does not know.', self._how(item))
        self.secrets.add(choice[0])
        return choice[0]

    def _how(self, item):
        where = 'in ' if os.path.isdir(self.given) else 'beside '
        return f'If you know it, put a file called Password.txt {where}{os.path.basename(self.given)} with the line "{item.name}: the password", then add it again.'

    def _wrong(self, item):
        return Stop('password', f'The password that comes with {item.name} is not the right one, or the file is damaged.', self._how(item))

    def clean(self, said):
        """What a tool said, short and without any password."""
        said = said.replace(self.work, '')  # first: a short password may be a part of its name
        for secret in sorted(self.secrets, key=len, reverse=True):
            said = said.replace(secret, '...')
        return ' '.join(said.split())[-400:]

    # -- Tools --

    def _either(self, names, item):
        for name in names:
            if find_tool(name) and (name != 'unar' or find_tool('lsar')):
                return name
        raise self._missing(names[0], item)

    def _missing(self, name, item):
        return Stop('tool', f'Homeport needs the free tool {name} to open {item.name}.',
                    f'Install it with "{TOOLS[name][1]}", or set HOMEPORT_TOOL_{name.upper().replace("-", "_")} to its full path. Then add the game again.')

    def _refused(self, item, said, with_password, tool=''):
        if tool == '7z' and item.kind in WITH_UNAR and 'unsupported method' in said.lower():
            return self._missing('unar', item)
        if re.search(r'(?i)password|decrypt', said):
            return self._wrong(item) if with_password else Stop('password', f'{item.name} has a password that Homeport does not know.', self._how(item))
        method = re.search(r'(?i)(?:unsupported|compression|unavailable) (?:method|codec)[: "\']*([\w.-]+)', said)
        if method:
            return Stop('shape', f'{item.name} is packed in a way that the free tool cannot open ({self.clean(method.group(1))}).')
        return self._wrong(item) if with_password else self._damaged(item, said)

    def _run(self, tool, options, out, item, size=0, password=None):
        """Unpack into `out`, and see that it did."""
        code, said = self._start(tool, options, out, item, password, size)
        if code:
            raise self._refused(item, said, bool(password), tool)
        if not os.listdir(out):
            raise Stop('shape', f'{tool} found nothing it can unpack in {item.name}.', self.clean(said))

    def _start(self, tool, options, out, item, password=None, size=0):
        """(exit code, what it said). Nothing it does can last for ever, fill the disk or land outside `out`."""
        program = find_tool(tool)
        if not program:
            raise self._missing(tool, item)
        if password and tool == 'go-unarc' and not self._hears(program):    # FreeArc's own
            options = [options[0], '-p' + password, *options[1:]]
        if not confined.works():
            raise Stop('tool', f'Homeport did not open {item.name}, because it cannot shut in the tool that would do it.',
                       'A package can be made to misuse such a tool, so Homeport runs it only where macOS keeps it away from your files and the network, and that does not work on this Mac now. '
                       'Homeport may have been started by a program that is shut in itself: open it from the Finder. Or unpack the game yourself and add its folder.')
        package = os.path.realpath(item.path)
        try:
            command = confined.command(confined.Tool(program), [package if o == item.path else o for o in options], package, out, self.temporary)
        except (OSError, ValueError) as error:
            raise Stop('tool', f'Homeport cannot run the free tool {tool} safely.', f'{error}. Install it with "{TOOLS[tool][1]}".')
        env = {'PATH': '/usr/bin:/bin', 'LANG': 'en_US.UTF-8', 'TMPDIR': self.temporary, 'HOME': self.temporary}
        if password and tool == 'go-unarc':
            env['UNARC_PASSWORD'] = password    # not in the command, where every program on this Mac could see it
        until = time.monotonic() + self.limits.seconds + (size or item.size) / self.limits.speed
        with tempfile.TemporaryFile(dir=self.work) as heard, tempfile.TemporaryFile(dir=self.work) as told:
            if password and tool == 'innoextract':
                told.write(password.encode() + b'\n')
                told.seek(0)
            process = subprocess.Popen(command, stdin=told, stdout=heard, stderr=subprocess.STDOUT, env=env, cwd=self.temporary)
            self.active.add(process)
            try:
                look = 0
                while process.poll() is None:
                    time.sleep(.02)
                    now = time.monotonic()
                    if now > until:
                        raise Stop('slow', f'{tool} did not finish with {item.name} and was stopped.')
                    if confined.memory(process.pid) > self.limits.memory:
                        raise Stop('memory', f'{tool} was stopped, because it took more than {size_words(self.limits.memory)} of memory to open {item.name}.',
                                   'The file may be damaged, or made to do that.' + self._more_memory())
                    if out and now > look:
                        self._watch(out, item)
                        look = now + max(1, 10 * (time.monotonic() - now))
            finally:
                if process.poll() is None:
                    process.terminate()
                    try:
                        process.wait(1)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait()
                self.active.discard(process)
            heard.seek(0)
            return process.returncode, heard.read(64 << 20).decode('utf-8', 'replace')

    def _more_memory(self):
        """What the person can do about it, when there is more to give."""
        if self.limits.memory >= most_memory():
            return ''
        return (' Some large packages do need more. If you trust this one, raise "Memory for unpacking" in Homeport\'s settings, under "Making games", '
                f'and add it again. This Mac can give up to {size_words(most_memory())}.')

    def _hears(self, program):
        """Whether it is go-unarc, which takes the password from its environment, under whatever name."""
        with open(program, 'rb') as f:
            return b'UNARC_PASSWORD' in f.read(64 << 20)

    # -- Safety --

    def _room(self, item, needs=0):
        free = shutil.disk_usage(self.work).free
        if free < needs + self.limits.spare:
            raise Stop('room', f'There is not enough room on the disk to unpack {item.name}.',
                       f'It needs {size_words(needs + self.limits.spare)} free, and {size_words(free)} are.')

    def check_names(self, files, item, copying=False):
        """Before anything is written: [(name, size, is a link)] as the archive lists them."""
        if len(files) > self.limits.files or sum(size for _, size, _ in files) > self.limits.bytes:
            raise Stop('size', f'{item.name} is too large to be a game that Homeport can make.')
        for name, _, link in files:
            if not inside(name) or link:
                raise Stop('unsafe', f'{item.name} is not safe to unpack, so Homeport did not.',
                           f'It has {"a link" if link else "a file that would land outside its folder"}: {name[:100]!r}.')
        self._room(item, 0 if copying else sum(size for _, size, _ in files))

    def _watch(self, out, item):
        """While a tool writes: an archive may list less than it holds."""
        self._room(item)
        count = total = 0
        for folder, _, names in os.walk(out):
            count += len(names)
            for name in names:
                try:
                    total += os.lstat(os.path.join(folder, name)).st_size
                except OSError:
                    pass
        if count > self.limits.files or total > self.limits.bytes:
            raise Stop('size', f'{item.name} is too large to be a game that Homeport can make.')

    def settle(self, out, item, empty=False):
        """After a tool: only plain files and folders, all readable by us and none of them a program that this Mac would run."""
        count = total = 0
        for folder, folders, names in os.walk(out):
            os.chmod(folder, 0o755)
            for name in folders + names:
                path = os.path.join(folder, name)
                info = os.lstat(path)
                if stat.S_ISDIR(info.st_mode):
                    os.chmod(path, 0o755)   # before os.walk looks into it
                    continue
                if not stat.S_ISREG(info.st_mode):
                    raise Stop('unsafe', f'{item.name} is not safe to unpack, so Homeport did not.', f'It has a link: {name[:100]!r}.')
                os.chmod(path, 0o644)
                count += 1
                total += info.st_size
        if count > self.limits.files or total > self.limits.bytes:
            raise Stop('size', f'{item.name} is too large to be a game that Homeport can make.')
        if not count and not empty:
            raise self._damaged(item)


def open_head(path):
    with open(path, 'rb') as f:
        return f.read(16)
