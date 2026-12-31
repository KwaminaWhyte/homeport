"""The programs that lie beside a game and belong to it, by what the game says of them: those that it names, although it starts them only
later, and those that set it up. make_game.py converts them as more_programs.py does those of a recipe."""
import os, re

import check_game

# They come with a game and are of no use here: they put parts of Windows in place, change the game's files or send reports.
SKIP = re.compile(r'(?:unins|uninst|.*redist|dx(?:web)?setup|directx|dotnet|oalinst|physx|vc_?.*x(?:86|64)|.*crash|.*report(?:er)?\d*$|.*updat|.*patch|.*prereq|.*[-_ ]debug$).*')
SETS_UP = re.compile(r'.*(?:config|setup|settings|options|konfig|einstellung).*')
WHOLE = re.compile(rb'(?<![\w\-+.$@~%])[\w\-+.$@~]+\.exe(?![\w\-+$@~])', re.I)
WIDE = re.compile(rb'(?<![\w\-+.$@~%]\0)(?:[\w\-+.$@~]\0)+\.\0e\0x\0e\0(?![\w\-+$@~]\0)', re.I)


def programs(exe, root):
    """{path in the game's folder: file}, without the game itself, installers and what has no use here."""
    found = {}
    for rel, _ in check_game.listing(root):
        path, (stem, ext) = os.path.join(root, rel), os.path.splitext(os.path.basename(rel).lower())
        if ext != '.exe' or SKIP.fullmatch(stem) or check_game.DECOY.search(os.path.basename(rel)) or check_game.REDIST.search(rel) or os.path.islink(path) or os.path.samefile(path, exe):
            continue
        head, tail = check_game.probe_file(path)
        if check_game.program_kind(head) == 'exe' and not check_game.magic_of(head, tail):
            found[rel] = path
    return found


def role_of(rel):
    return 'setup' if SETS_UP.fullmatch(os.path.splitext(os.path.basename(rel).lower())[0]) else 'part'


def named(exe, root):
    """[(role, path)] of those whose whole file name stands in the program. Two of one name: the nearer one."""
    with open(exe, 'rb') as f:
        data = f.read()
    names = {m.group().decode('latin-1').lower() for m in WHOLE.finditer(data)} | {m.group().decode('utf-16le').lower() for m in WIDE.finditer(data)}
    nearest = {}
    for rel in sorted(programs(exe, root), key=lambda rel: (rel.count('/'), rel.lower())):
        nearest.setdefault(os.path.basename(rel).lower(), rel)
    return [(role_of(rel), rel) for name, rel in sorted(nearest.items()) if name in names]


def setups(exe, root):
    """[(role, path)] of those beside the game itself that set it up, by their names: a game that asks for one does not always say which."""
    beside = os.path.dirname(os.path.realpath(exe))
    return [('setup', rel) for rel, path in sorted(programs(exe, root).items()) if role_of(rel) == 'setup' and os.path.dirname(os.path.realpath(path)) == beside]


def title_of(rel, others):
    """The words on its button beside Play."""
    return 'Set up' if 'Set up' not in others else f'Set up ({os.path.splitext(os.path.basename(rel))[0]})'
