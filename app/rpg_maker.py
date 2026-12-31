"""Games made with RPG Maker 2000 or 2003 may share pictures and sounds that lie in a package of their own, the runtime package (RTP), which a
player installs once for all of them. A game that lacks it stops at the first picture. Its RPG_RT.ini says when it brings everything itself."""
import os, re

FOLDERS = {'backdrop', 'battle', 'charset', 'chipset', 'faceset', 'gameover', 'monster', 'music', 'panorama', 'picture', 'sound', 'system', 'title'}
NEEDS = 'It may need the shared files of RPG Maker'


def at_top(files):
    """The folder ('' or 'a/b/') that holds the game, by the two files that every one of them has, or None."""
    small = {f.lower(): f for f in files}
    for low, name in small.items():
        if low.rpartition('/')[2] == 'rpg_rt.ldb' and low[:-3] + 'lmt' in small:
            return name[:-len('RPG_RT.ldb')]
    return None


def brings_all(ini):
    """What RPG_RT.ini says. Without a word about it the package is expected."""
    return bool(re.search(rb'(?im)^\s*FullPackageFlag\s*=\s*1\s*$', ini.replace(b'\r', b'\n')))


def packages(files, top):
    """Folders in the copy that look like the shared package itself: its folders and no game in them."""
    inside = {}
    for f in files:
        parts = f.lower().split('/')
        for i, part in enumerate(parts[:-1]):
            if part in FOLDERS:
                inside.setdefault(f[:len('/'.join(parts[:i]))], set()).add(part)
    return sorted(folder for folder, found in inside.items() if len(found) >= 8 and folder.strip('/') != top.strip('/'))


def advice(files, read):
    """What to tell the player, or None. `read(name)` gives the start of a small file."""
    top = at_top(files)
    if top is None:
        return None
    ini = next((f for f in files if f.lower() == top.lower() + 'rpg_rt.ini'), None)
    if ini and brings_all(read(ini) or b''):
        return None
    if there := packages(files, top):
        return ['The game was made with RPG Maker 2000 or 2003 and uses pictures and sounds that many such games share.',
                f'They seem to be in "{os.path.basename(there[0].rstrip("/")) or "this copy"}". Copy the folders in there into the game\'s folder, and keep the game\'s own file where both have one.']
    return ['The game was made with RPG Maker 2000 or 2003 and may use pictures and sounds that many such games share. They are not in this copy.',
            'They are called the runtime package, or RTP. Get the one for its version from the maker of RPG Maker, and copy its folders into the game\'s folder. Keep the game\'s own file where both have one.']
