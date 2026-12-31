"""Games for DOS and for arcade machines, which come with a Windows program that only stands in for the machine. Used by check_game.py: what is
in a copy says it before any program is looked at, or the emulator would pass for the game."""
import os, re

EMULATORS = (       # its program, its name, whether there is one for the Mac
    (r'dosbox([-_ ]?(x|staging|ece|svn))?[-_.\d]*', 'DOSBox', True),
    (r'scummvm', 'ScummVM', True),
    (r'(arcade|ui)?mame(ui|plus)?(32|64)?(pp?)?[-_.\d]*', 'MAME', True),
    (r'(fbneo|fbalpha|fba|finalburn.*)(32|64)?', 'FinalBurn', False),
    (r'supermodel', 'Supermodel', False), (r'demul', 'DEmul', False), (r'emulator_multicpu', 'Model 2 Emulator', False),
)
LOADERS = re.compile(r'(?i)(teknoparrot(ui)?|openparrot(loader|win32|x64)?(64)?|typex_?loader|ttx_?(monitor|config|loader)|zeroloader)\.(exe|dll)'
                     r'|idmacdrv(32|64)\.dll|segatools\.ini|mxsegaboot.*\.exe')


def emulator(name):
    stem, ext = os.path.splitext(os.path.basename(name).lower())
    return next(((words, mac) for pattern, words, mac in EMULATORS if ext == '.exe' and re.fullmatch(pattern, stem)), None)


def what(files, windows):
    """(title, advice) or None. `files` are paths in the copy, `windows` those of its programs that are for Windows and no helpers."""
    names = [os.path.basename(f) for f in files]
    if any(LOADERS.fullmatch(n) for n in names):
        return 'It was made for an arcade machine', [
            'The game looks for the parts of an arcade machine, and starts through a loader that stands in for them. Homeport cannot convert that.',
            'If the game also came out for Windows PCs, that version may work.']
    there = {f: found for f in files if (found := emulator(f))}
    if there and not [w for w in windows if w not in there]:
        words, mac = next(iter(there.values()))
        dos, scumm = words == 'DOSBox', words == 'ScummVM'
        title = 'It is a DOS game with DOSBox' if dos else f'It is an old game with {words}' if scumm else f'It is an arcade game with {words}'
        return title, [f'{words} is the only Windows program in here. The game itself is for {"DOS" if dos else "other machines" if scumm else "an arcade machine"}, so there is nothing for Homeport to convert.',
                       f'{words} is free, and there is one for the Mac. It can use the files in this folder.' if mac else 'Homeport does not convert emulators.']
    if not windows and not any(n.lower().endswith('.exe') for n in names) and any(n.lower().endswith('.com') for n in names):
        return 'It is a DOS program', ['DOSBox, which is free, runs these on a Mac.']
    return None
