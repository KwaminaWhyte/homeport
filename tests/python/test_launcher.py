"""--picture is taken of the program that runs then: here of the game that a launcher started before it ended. --shot is the launcher's own.
    test_launcher.py <windows-launcher>"""
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile


def main():
    failed = []
    with tempfile.TemporaryDirectory() as work:
        home, game = pathlib.Path(work, 'home'), pathlib.Path(work, 'the game')
        (home / 'Library/Application Support').mkdir(parents=True), game.mkdir()
        shutil.copy2(sys.argv[1], game / 'first.exe')
        (game / 'programs.txt').write_text('game\tfirst.exe\tfirst.exe\n')
        environment = {**os.environ, 'HOME': str(home), 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy', 'RR95_DEBUG_OUTPUT': '1'}
        long = pathlib.Path(work, 'a folder with a long name' * 5)  # longer than a test option used to be
        long.mkdir()
        for option, wanted in (('--picture', True), ('--shot', False)):
            picture = long / f'{option}.png'
            # The pipe is open until the game has ended too.
            ran = subprocess.run([game / 'first.exe', '--clock', 'virtual', option, f'1500:{picture}', '--quit', '2000'], env=environment, capture_output=True, text=True, timeout=60)
            print(ran.stdout + ran.stderr, end='')
            if ran.returncode:
                failed.append(f'{option}: the launcher ended with {ran.returncode}')
            if picture.exists() != wanted or (wanted and picture.read_bytes()[:4] != b'\x89PNG'):
                failed.append(f'{option}: {"no picture of the game" if wanted else "a picture that nobody asked for"}')
            if wanted and 'window "the game"' not in ran.stderr:
                failed.append(f'{option}: not a picture of the game\'s window')
    for what in failed:
        print('FAILED ', what)
    return bool(failed)


if __name__ == '__main__':
    sys.exit(main())
