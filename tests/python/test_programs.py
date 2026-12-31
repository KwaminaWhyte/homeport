"""A game of several programs, as an app has them: the list beside them, one that starts the others, and a helper that ends when the game has.
    test_programs.py <windows-programs> [<clock>]"""
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import time


def alive(number):
    try:
        os.kill(number, 0)
    except ProcessLookupError:
        return False
    return True


def main():
    made, clock = pathlib.Path(sys.argv[1]).resolve(), sys.argv[2] if len(sys.argv) > 2 else 'virtual'
    with tempfile.TemporaryDirectory() as work:
        game, home = pathlib.Path(work, 'the game'), pathlib.Path(work, 'home')
        (home / 'Library/Application Support').mkdir(parents=True), game.mkdir()
        for name in ('first.exe', 'second'):
            shutil.copy2(made, game / name)
        # What an installer would have put into the player's folders. One of the files is there already.
        for place, text in ((game / 'player/Documents/The Game/cache/empty', ''), (game / 'player/Documents/The Game/config.txt', 'new'), (game / 'player/AppData/The Game/a.cfg', 'a'),
                            (home / 'Documents/The Game/config.txt', 'the player\'s')):
            place.parent.mkdir(parents=True, exist_ok=True)
            place.write_text(text)
        (game / 'programs.txt').write_text('game\tfirst.exe\tfirst.exe\nhelper\tsecond\ttools/second.exe\n')
        environment = {**os.environ, 'HOME': str(home), 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy', 'RR95_DEBUG_OUTPUT': '1', 'PROGRAMS_CHECK': '1'}
        said = pathlib.Path(work, 'said.txt')  # no pipe: the helper would hold its other end
        with open(said, 'w') as out:
            program = subprocess.Popen([game / 'first.exe', '--clock', clock], env=environment, stdout=out, stderr=out, start_new_session=True)
            try:
                code = program.wait(timeout=90)
            except subprocess.TimeoutExpired:
                code = 'no answer in 90 seconds'
                os.killpg(program.pid, 9)
        print(said.read_text(errors='replace'), end='')
        failed = [f'the program ended with {code}'] if code else []
        documents, settings = home / 'Documents/The Game', list(home.glob('Library/**/The Game/a.cfg'))
        if not (documents / 'cache/empty').is_file() or (documents / 'config.txt').read_text() != 'the player\'s' or [p.read_text() for p in settings] != ['a']:
            failed.append(f'the player\'s files: {sorted(str(p.relative_to(home)) for p in home.rglob("*"))}')
        # What it tried to start and is not in the app: Homeport converts that and tries again.
        noted = [line for path in home.rglob('not converted/programs.txt') for line in path.read_text().splitlines()]
        if sorted((line.split('\t')[0], pathlib.Path(line).name) for line in noted) != [('helper', 'engine.exe'), ('part', 'not_ours.exe')]:
            failed.append(f'noted for Homeport: {noted}')
        told = list(pathlib.Path(work).rglob('helper.txt'))
        if not told:
            failed.append('nobody wrote the number of the helper')
        else:
            helper, until = int(told[0].read_text()), time.time() + 15
            if not alive(helper):
                failed.append('the helper ended before the game')
            while alive(helper) and time.time() < until:
                time.sleep(0.1)
            if alive(helper):
                failed.append('the helper goes on without the game')
                os.kill(helper, 9)
    for what in failed:
        print('FAILED ', what)
    return bool(failed)


if __name__ == '__main__':
    sys.exit(main())
