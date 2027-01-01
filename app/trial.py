"""Runs a freshly built game out of sight and takes its preview picture. Used by make_game.py."""
import os, shutil, tempfile


def try_out(recipe, runner, work, capture, run, find_tool, Problem, beside_module):
    """Runs the game out of sight, with a home folder of its own, and takes a picture of it, or of the program that it started.
    Returns (picture path or None, warnings). A preview is mandatory unless the recipe says otherwise."""
    picture = recipe.get('picture')
    if not picture:
        return None, ['No preview picture is set for this game.']
    required = picture.get('required', picture.get('mode', 'required') != 'warn')
    # A game that keeps Windows' 260-character path limit needs a short home for its trial as well as for play.
    trial = tempfile.mkdtemp(prefix='homeport-trial-', dir='/tmp') if os.path.isdir('/tmp') and os.access('/tmp', os.W_OK) else work
    home, shot = os.path.join(trial, 'home'), os.path.join(work, 'picture.png')
    try:
        temporary = os.path.join(home, 'tmp')  # what a game leaves in the shared one, such as "I am running", would change the next trial
        for folder in (os.path.join(home, 'Library/Application Support'), temporary):
            os.makedirs(folder, exist_ok=True)
        # The player has not seen it yet, so it reaches nobody. See kit/src/platform/posix/network.c.
        own = os.path.join(home, 'Library/Application Support', recipe['id'])
        os.makedirs(own, exist_ok=True)
        with open(os.path.join(own, 'kit-settings.txt'), 'w', encoding='utf-8') as f:
            f.write('network\t0\n')
        at = picture['at']
        command = [runner, '--clock', 'virtual', *picture.get('options', []), '--picture', f'{at}:{shot}', '--quit', str(at + 500)]
        failed = f'{recipe["title"]} was built but did not start properly.'
        wait = picture.get('timeout', 60)
        code, output, timed_out = capture(command, {'HOME': home, 'TMPDIR': temporary, 'PATH': '/usr/bin:/bin', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy'}, wait)
        problem = None
        if timed_out:
            problem = Problem(failed, f'It did not answer in {wait} seconds.')
        elif code not in recipe.get('exit_codes', [0]) or not os.path.exists(shot):
            reasons = beside_module('reasons')
            asked = reasons.asks_first(code, output)
            problem = Problem(f'{recipe["title"]} asks something first.', asked) if asked else Problem(failed, reasons.ended(code, output))
            problem.asks = bool(asked)
        else:
            plain = os.path.join(work, 'picture.bmp')
            run(find_tool('sips'), '-s', 'format', 'bmp', shot, '--out', plain)
            with open(plain, 'rb') as f:
                data = f.read()
            start = int.from_bytes(data[10:14], 'little')
            size = int.from_bytes(data[28:30], 'little') // 8
            if len({data[i:i + 3] for i in range(start, len(data) - 3, size * 7)}) < 3:
                problem = Problem(failed, 'Its picture stayed empty.')
        if problem:
            if required:
                raise problem
            return None, [f'Preview warning: {problem} {problem.detail}'.strip()]
        return shot, []
    finally:
        if trial != work:
            keep(home, os.path.join(work, 'home'), recipe['id'])
            shutil.rmtree(trial, ignore_errors=True)


def keep(home, kept, program):
    """What the program asked for and did not find is read after the trial (found_modules.py), when the trial's own home is gone."""
    own = os.path.join('Library/Application Support', program)
    there, target = os.path.join(home, own, 'not converted'), os.path.join(kept, own, 'not converted')
    if not os.path.isdir(there):
        return
    shutil.rmtree(target, ignore_errors=True)
    shutil.copytree(there, target, symlinks=True)
    lines = os.path.join(target, 'programs.txt')        # with each program's place in that home
    if os.path.isfile(lines):
        with open(lines, 'rb') as f:
            text = f.read()
        for old in (os.path.realpath(home), home):
            text = text.replace(os.fsencode(old) + b'/', os.fsencode(os.path.realpath(kept)) + b'/')
        with open(lines, 'wb') as f:
            f.write(text)


def starts(runner, capture):
    """Whether a program that is for the player to use, such as a game's settings, comes as far as to wait for them."""
    with tempfile.TemporaryDirectory(prefix='homeport-trial-') as home:
        os.makedirs(os.path.join(home, 'Library/Application Support'))
        code, _, timed_out = capture([runner, '--clock', 'virtual', '--quit', '3000'], {'HOME': home, 'TMPDIR': home, 'PATH': '/usr/bin:/bin', 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy'}, 60)
    return not timed_out and code in (0, 78)     # 78: it asks something
