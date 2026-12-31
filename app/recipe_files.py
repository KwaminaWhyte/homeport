"""Which files of a game's folder a recipe's patterns mean: see `files` in README.md.

A pattern is compared folder by folder and without regard to case. `*`, `?` and `[..]` stay inside one name. `**` as a whole
part is any number of folders, none too: `**/*.dat` also takes the .dat files at the top. As the last part it is every
file below, at any depth, so `**` alone is the whole folder. Inside a name (`data**`) it is any text, folders included."""
import fnmatch, functools, os, re

import room

from player_files import PLACE


def part_expression(part):
    """One name of a pattern, without the end mark that fnmatch adds."""
    made = ''
    for piece in re.split(r'(\*\*+|\*|\?|\[!?\]?[^\]]*\])', part):
        if piece.startswith('**'): made += '.*'
        elif piece == '*': made += '[^/]*'
        elif piece == '?': made += '[^/]'
        elif piece.startswith('[') and piece.endswith(']') and len(piece) > 2: made += '(?!/)' + fnmatch.translate(piece)[4:-3]
        else: made += re.escape(piece)
    return made


@functools.lru_cache(maxsize=None)
def expression(pattern):
    *folders, last = pattern.lower().split('/')
    made = ''.join('(?:[^/]+/)*' if part == '**' else part_expression(part) + '/' for part in folders)
    return re.compile(made + ('.+' if last == '**' else part_expression(last)), re.S)


def choose_files(pattern, everything):
    matches = expression(pattern).fullmatch
    return [f for f in everything if matches(f.lower())]


def game_files(recipe, root):
    """Every file in the folders that the recipe's file and module patterns can reach."""
    firsts = set()
    for pattern in [*recipe.get('files', []), *recipe.get('modules', [])]:
        first = pattern.lower().split('/')[0]
        if '**' in first: firsts.add('.*')
        elif '/' in pattern: firsts.add(part_expression(first))
    everything = []
    for top in sorted(os.listdir(root)):
        path = os.path.join(root, top)
        if top == PLACE:
            continue
        if not os.path.isdir(path):
            if top != '.DS_Store':
                everything.append(top)
        elif any(re.fullmatch(first, top.lower(), re.S) for first in firsts):
            for folder, folders, names in os.walk(path):
                folders.sort()
                everything += [os.path.relpath(os.path.join(folder, n), root).replace(os.sep, '/') for n in names if n != '.DS_Store']
    return everything


def pattern_optional(pattern, recipe):
    low = pattern.lower()
    return any(fnmatch.fnmatchcase(low, str(lack).lower()) for lack in recipe.get('may_lack', []))


def copy_game(recipe, root, to, problem):
    """The files the game reads, and the DLL modules it loads. Names match without regard to case, as on Windows.
    Returns the absolute paths of the module files. problem(what, more) is raised."""
    everything = game_files(recipe, root)
    copied = set()
    if os.stat(root).st_dev != os.stat(to).st_dev:      # on the same disk a copy takes no room
        reached = {rel for pattern in [*recipe.get('files', []), *recipe.get('modules', [])] for rel in choose_files(pattern, everything)}
        room.need(sum(os.lstat(os.path.join(root, rel)).st_size for rel in reached), to, recipe['title'], problem)

    def take(pattern):
        chosen = choose_files(pattern, everything)
        for rel in chosen:
            if rel in copied:
                continue
            copied.add(rel)
            source, target = os.path.join(root, rel), os.path.join(to, rel)
            if os.path.islink(source):
                continue
            os.makedirs(os.path.dirname(target), exist_ok=True)
            room.copy_file(source, target)
        return chosen

    for pattern in recipe.get('files', []):
        chosen = take(pattern)
        if not chosen and not pattern_optional(pattern, recipe):
            raise problem('Some of the game\'s files are missing.', f'Nothing like {pattern} beside {os.path.basename(recipe["program"]["path"])}. '
                          'Choose the whole folder or .zip, not only the .exe.')
    modules = []
    for pattern in recipe.get('modules', []):
        chosen = take(pattern)
        if not chosen and not pattern_optional(pattern, recipe):
            raise problem('Some of the game\'s programs are missing.', f'Nothing like {pattern} beside {os.path.basename(recipe["program"]["path"])}. '
                          'Choose the whole folder or .zip, not only the .exe.')
        modules += [os.path.join(root, rel) for rel in chosen if not os.path.islink(os.path.join(root, rel))]
    if recipe.get('start_in'):
        os.makedirs(os.path.join(to, recipe['start_in']), exist_ok=True)
    return sorted(set(modules))
