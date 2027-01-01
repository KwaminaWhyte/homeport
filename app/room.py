"""Room on the disk: how large a game may be, copies that take none, and what was unpacked, kept for the next time."""
import ctypes, errno, hashlib, json, os, shutil, time

SPARE = 1 << 30                 # stays free
MOST, LEAST_FREE = 30 << 30, 15 << 30   # what the kept packages may take, and what has to be free beside them


def words(size):
    return f'{size / 1e9:.1f} GB' if size >= 1e9 else f'{max(size // 1000000, 1)} MB'


def need(size, folder, title, problem):
    """problem(text, detail, mac=True) is raised when `size` more bytes would not leave SPARE free on the disk of `folder`."""
    free = shutil.disk_usage(folder).free
    if free < size + SPARE:
        raise problem(f'There is not enough room on your Mac for {title}.', f'It needs {words(size + SPARE)} free, and {words(free)} are. Make some room, then try again.', mac=True)


_c = ctypes.CDLL(None, use_errno=True)
_c.listxattr.restype = ctypes.c_ssize_t


def copy_file(source, target):
    """The data alone, as shutil.copyfile does. On one APFS disk both share it until one of them is changed, so it takes no time and no room."""
    names = os.fsencode(source), os.fsencode(target)
    if _c.clonefile(*names, 1 | 2):     # not a link's aim, and not the owner
        return shutil.copyfile(source, target)
    os.chmod(target, 0o644)
    size = _c.listxattr(names[1], None, ctypes.c_size_t(0), 1)
    if size > 0:                        # such as "this came from the internet", which the app's own files must not say
        room = ctypes.create_string_buffer(size)
        got = _c.listxattr(names[1], room, ctypes.c_size_t(size), 1)
        for name in room.raw[:max(got, 0)].split(b'\0'):
            if name:
                _c.removexattr(names[1], name, 1)
    return target


def tree(folder):
    """(files, bytes) in it."""
    count = size = 0
    for at, _, names in os.walk(folder):
        for name in names:
            count, size = count + 1, size + os.lstat(os.path.join(at, name)).st_size
    return count, size


STEPS = 2       # one more when an older Homeport left a package not fully unpacked: 2 is since peel_patch.py


class Kept:
    """Folders <key>/game with an about.json each. The key says which package it was: a package that changed is unpacked again."""
    def __init__(self, folder):
        self.folder = folder

    @staticmethod
    def key(place):
        lines = [f'steps {STEPS}']
        for path in ([os.path.join(place, n) for n in sorted(os.listdir(place))] if os.path.isdir(place) else [place]):
            info = os.stat(path)
            lines.append(f'{os.path.realpath(path)}\t{info.st_size if os.path.isfile(path) else -1}\t{info.st_mtime_ns}')
        return hashlib.sha256('\n'.join(lines).encode('utf-8', 'surrogateescape')).hexdigest()[:32]

    def _all(self):
        """The ones used longest ago first."""
        out = []
        for name in os.listdir(self.folder) if self.folder and os.path.isdir(self.folder) else []:
            about = os.path.join(self.folder, name, 'about.json')
            try:
                with open(about, encoding='utf-8') as f:
                    out.append((os.stat(about).st_mtime, int(json.load(f)['bytes']), name))
            except (OSError, ValueError, KeyError, TypeError):
                out.append((0, 0, name))
        return sorted(out)

    def _drop(self, name):
        shutil.rmtree(os.path.join(self.folder, name), ignore_errors=True)

    def find(self, place):
        """(the loose game, how it was unpacked), or None. One that is no longer whole is taken away."""
        if not self.folder:
            return None
        name = self.key(place)
        own = os.path.join(self.folder, name)
        if not os.path.isdir(own):
            return None
        try:
            with open(os.path.join(own, 'about.json'), encoding='utf-8') as f:
                about = json.load(f)
            if tree(os.path.join(own, 'game')) == (about['files'], about['bytes']):
                os.utime(os.path.join(own, 'about.json'))
                return os.path.join(own, 'game'), about['trail']
        except (OSError, ValueError, KeyError, TypeError):
            pass
        self._drop(name)
        return None

    def keep(self, place, loose, trail):
        """Moves the loose game here, when there is room enough. Only on the same disk: another copy is not worth it."""
        if not self.folder:
            return False
        name, (files, size) = self.key(place), tree(loose)
        if size > MOST or shutil.disk_usage(loose).free < LEAST_FREE:
            return False
        own = os.path.join(self.folder, name)
        self._drop(name)
        try:
            os.makedirs(own)
            os.rename(loose, os.path.join(own, 'game'))
            with open(os.path.join(own, 'about.json'), 'w', encoding='utf-8') as f:
                json.dump({'package': os.path.basename(place.rstrip('/')), 'files': files, 'bytes': size, 'trail': trail, 'made': int(time.time())}, f)
        except OSError as error:
            self._drop(name)
            if error.errno not in (errno.EXDEV, errno.ENOSPC, errno.EACCES, errno.EPERM):
                raise
            return False
        self.tidy(MOST, name)
        return True

    def tidy(self, most, but=None):
        """The ones used longest ago go until the rest takes no more than `most`."""
        there = self._all()
        total = sum(size for _, size, _ in there)
        for _, size, name in there:
            if total <= most:
                break
            if name != but:
                self._drop(name)
                total -= size

    def make_room(self, folder):
        """Before a game is made: what is kept only for speed goes first when the disk is nearly full."""
        if self.folder and shutil.disk_usage(folder).free < LEAST_FREE:
            self.tidy(0)
