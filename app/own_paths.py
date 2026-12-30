"""own_paths.py <Homeport.app> [folder ...]: nobody who gets the app learns the name or the folders of whoever built it.

Names every file that holds the home folder of the person who runs this, /Users/ with their name, or one of the folders, in what is
written in it, in its own name or in where a link points. Ends with 1 if there is one. The home folder is asked of the system and not
of HOME, which tests change. The address of the project on GitHub has no such path, so it may hold the same name."""
import os, pwd, re, sys


def pattern(name, home, folders=()):
    """Finds the paths in bytes, as 8-bit and as 16-bit text. /Users/me is not found in /Users/menu."""
    paths = {p.rstrip('/') for p in (f'/Users/{name}', home, *folders)} - {''}
    end = r'(?![\w-])'
    return re.compile('|'.join([f'(?:{re.escape(p)}){end}' for p in sorted(paths)]
                               + [''.join(re.escape(c) + r'\x00' for c in p) + r'(?![\w-]\x00)' for p in sorted(paths)]).encode(), re.I)


def told(app, find):
    """(file, what was found) for each file and link in the app."""
    for folder, folders, files in os.walk(app):
        for name in sorted(folders + files):
            path = os.path.join(folder, name)
            inside = os.path.relpath(path, app)
            texts = [('/' + inside).encode()]
            if os.path.islink(path): texts.append(os.readlink(path).encode())
            elif os.path.isfile(path):
                with open(path, 'rb') as f: texts.append(f.read())
            for text in texts:
                if found := find.search(text):
                    yield inside, text[found.start():found.start() + 160].split(b'\n')[0].replace(b'\0', b'').decode('latin-1')
                    break


def main():
    app, *folders = sys.argv[1:]
    if not os.path.isdir(app): sys.exit(f'{app} is not there')
    me = pwd.getpwuid(os.getuid())
    found = list(told(app, pattern(me.pw_name, me.pw_dir, map(os.path.abspath, folders))))
    for file, what in found: print(f'{file} holds a path of this Mac: {"".join(c for c in what if c.isprintable())}', file=sys.stderr)
    sys.exit(1 if found else 0)


if __name__ == '__main__':
    main()
