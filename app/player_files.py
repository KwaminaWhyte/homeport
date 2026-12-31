"""What an installer puts into the player's own folders and not beside the game. Homeport unpacks an installer without running it, so what
it would do there is read from it (peel.py): files with a place in Documents or in the settings, and archives that it hands to 7-Zip with
such a place as the target, as that of Rigs of Rods does. They go along in the app, and the kit copies them to the player at the first
start, without touching what is there (kit/src/platform/posix/player_files.c)."""
import os, shutil

PLACE = 'Homeport player files'     # in the unpacked game's folder; the game's own copy is made without it
IN_THE_APP = 'player'               # below Contents/Resources
FOLDERS = {'userdocs': 'Documents', 'userappdata': 'AppData', 'localappdata': 'LocalAppData'}  # Inno Setup's names, and those that the kit knows


def merge(source, target):
    """Files that are there already stay."""
    for folder, _, names in os.walk(source):
        to = os.path.join(target, os.path.relpath(folder, source))
        os.makedirs(to, exist_ok=True)
        for name in names:
            if not os.path.lexists(os.path.join(to, name)):
                shutil.move(os.path.join(folder, name), os.path.join(to, name))
    shutil.rmtree(source)


def gather(out, app, unpacked):
    """`out` is what the installer held, by Inno Setup's names, `app` the game in it. unpacked is [(folder with an archive's files, Inno Setup's
    name of the target, the folder below it)]."""
    for kind, name in FOLDERS.items():
        if os.path.isdir(os.path.join(out, kind)):
            merge(os.path.join(out, kind), os.path.join(app, PLACE, name))
    for source, kind, below in unpacked:
        merge(source, os.path.join(app, PLACE, FOLDERS[kind], *below.replace('\\', '/').split('/')))


def carry(root, resources):
    """Into the app. The game may lie some folders deep in what was unpacked."""
    place = os.path.abspath(root)
    for _ in range(8):
        found = os.path.join(place, PLACE)
        if os.path.isdir(found) and not os.path.islink(found):
            shutil.copytree(found, os.path.join(resources, IN_THE_APP), dirs_exist_ok=True)
            return True
        place = os.path.dirname(place)
    return False
