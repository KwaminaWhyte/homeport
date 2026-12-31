"""Puts a new app in the place of the one that was made earlier. The old app, and the player's copy of its files with the saves
in it, change in one step at the very end or not at all. Used by make_game.py put."""
import ctypes, os, plistlib, shutil, subprocess, tempfile

SWAP = 2    # RENAME_SWAP of renamex_np(2): two folders change places in one step


def mark(parts):
    """What goes into an app's Info.plist: which parts of Homeport it is made with. app/parts.sh writes them down."""
    try:
        with open(os.path.join(parts, 'version'), encoding='ascii') as f:
            return {'HomeportParts': f.read().strip()}
    except (OSError, ValueError):
        return {}


def is_open(app):
    """Whether a program inside the app runs, however it was started."""
    inside = os.path.realpath(app) + os.sep
    listed = subprocess.run(['/bin/ps', '-axo', 'comm='], stdin=subprocess.DEVNULL, capture_output=True, text=True, errors='replace').stdout
    return any(os.path.realpath(line).startswith(inside) for line in listed.splitlines() if os.path.basename(app) in line)


def change_places(a, b):
    if ctypes.CDLL(None, use_errno=True).renamex_np(os.fsencode(a), os.fsencode(b), SWAP) == 0:
        return
    aside = a + '.aside'    # a disk that cannot do it in one step
    os.rename(a, aside)
    try:
        os.rename(b, a)
    except BaseException:
        os.rename(aside, a)
        raise
    os.rename(aside, b)


class Files:
    """The player's copy of the game's files, brought up to date beside the one in use. Folders named game-* are nobody's saves."""
    def __init__(self, support, recipe_id, manifest, copy):
        self.id, self.names, self.copy = recipe_id, ('game', manifest), copy
        self.home, self.work, self.changed = os.path.join(support, recipe_id), None, []

    def renew(self, refresh):
        """refresh(support) works in a copy. Nothing in use is touched before it is done."""
        os.makedirs(self.home, exist_ok=True)
        self.work = tempfile.mkdtemp(prefix='game-new-', dir=self.home)
        there = os.path.join(self.work, self.id)
        os.mkdir(there)
        for name in self.names:
            if os.path.lexists(os.path.join(self.home, name)):
                self.copy(os.path.join(self.home, name), there)
        refresh(self.work)

    def use(self):
        for name in self.names:
            new, now = os.path.join(self.work, self.id, name), os.path.join(self.home, name)
            if os.path.lexists(new):
                swapped = os.path.lexists(now)
                (change_places if swapped else os.rename)(new, now)
                self.changed.append((new, now, swapped))

    def back(self):
        while self.changed:
            new, now, swapped = self.changed.pop()
            (change_places if swapped else os.rename)(now, new)

    def tidy(self):
        if self.work:
            shutil.rmtree(self.work, ignore_errors=True)


def put(app, target, copy, files, refresh):
    """The app goes to `target`, and `files` (or None) with it. False, and nothing changed, when the app there is open."""
    waiting, there = tempfile.mkdtemp(prefix='.making-', dir=os.path.dirname(target)), os.path.lexists(target)
    try:
        copy(app, waiting)      # all that takes room comes first
        if files:
            files.renew(refresh)
        if there and is_open(target):
            return False
        try:
            if files:
                files.use()
            (change_places if there else os.rename)(os.path.join(waiting, os.path.basename(app)), target)
        except BaseException:
            if files:
                files.back()
            raise
        return True
    finally:
        shutil.rmtree(waiting, ignore_errors=True)
        if files:
            files.tidy()


def is_marked(app, mark):
    """Whether Homeport made this app."""
    try:
        with open(os.path.join(app, 'Contents/Info.plist'), 'rb') as f:
            return mark in plistlib.load(f)
    except (OSError, plistlib.InvalidFileException, ValueError):
        return False
