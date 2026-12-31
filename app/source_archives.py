#!/usr/bin/env python3
"""source_archives.py <Homeport.app> <build folder> <empty folder>

Gathers the source that lies beside a Homeport on the releases page: that of each program and library in it under the GNU GPL or LGPL. What
these are is read from the app's own list (Source-code.txt, which app/licences.py writes), so the two cannot differ. An archive that a build
has fetched already is taken from there; each must have the checksum of the list. Unity's Mono is fetched by its own script."""
import glob, hashlib, os, re, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
END = 'ask for no source'       # what the list has below these words is there as a courtesy
MONO = 'kit/third_party/mono'


def wanted(text):
    """Each archive of the list that has to go along: its address and its checksum, sha256 or Go's h1."""
    if END not in text:
        raise ValueError('Source-code.txt has changed: it no longer says where the GNU GPL and LGPL programs end')
    found = re.findall(r'^ +(https://\S+)\n +(?:sha256 ([0-9a-f]{64})|(h1:\S+=))$', text.split(END)[0], re.M)
    return [(address, sha or go) for address, sha, go in found]


def name(address):
    """A file name that says what it is: a tag alone, such as 1.1.tar.gz, does not."""
    go = re.fullmatch(r'https://proxy\.golang\.org/(.+)/@v/(.+)\.zip', address)
    if go:
        return go[1].removeprefix('github.com/n0madic/').replace('/', '-') + f'-{go[2]}.zip'
    git = re.fullmatch(r'https://github\.com/[^/]+/([^/]+)/archive/(?:refs/tags/)?(.+)', address)
    return f'{git[1]}-{git[2]}' if git else address.rsplit('/', 1)[1]


def sha256(file):
    with open(file, 'rb') as f:
        return hashlib.sha256(f.read()).hexdigest()


def from_go(address, checksum, file):
    """Go checked the archive when it fetched it, and wrote the checksum beside it."""
    cache = subprocess.run(['go', 'env', 'GOMODCACHE'], capture_output=True, text=True, check=True).stdout.strip()
    there = f'{cache}/cache/download/' + address.removeprefix('https://proxy.golang.org/')
    with open(there + 'hash', encoding='utf-8') as f:
        if f.read().strip() != checksum:
            raise ValueError(f'{there} is not the module of the list')
    shutil.copyfile(there, file)


def mono(out, kept):
    """Each Mono as its script fetches it: with the submodules it is built from, and our patch. They are large, so those that were made are kept
    in a folder that is named after the script and the patches: with one of these changed, they are fetched again."""
    recipe = [f'{ROOT}/{MONO}/fetch.sh'] + sorted(glob.glob(f'{ROOT}/{MONO}/patches/*'))
    kept = f'{kept}/' + hashlib.sha256(''.join(sha256(file) for file in recipe).encode()).hexdigest()[:16]
    if not os.path.isdir(kept):
        with tempfile.TemporaryDirectory() as folder:
            shutil.copy(recipe[0], folder)
            shutil.copytree(f'{ROOT}/{MONO}/patches', f'{folder}/patches')
            subprocess.run([f'{folder}/fetch.sh'], check=True)
            os.makedirs(kept + '.part', exist_ok=True)
            for year in sorted(year for year in os.listdir(f'{folder}/upstream') if os.path.isdir(f'{folder}/upstream/{year}')):
                os.rename(f'{folder}/upstream/{year}', f'{folder}/upstream/mono-unity-{year}')
                subprocess.run(['tar', '-C', f'{folder}/upstream', '--options', 'xz:compression-level=6,xz:threads=0', '-cJf',
                                f'{kept}.part/mono-unity-{year}-source.tar.xz', f'mono-unity-{year}'], check=True)
        os.rename(kept + '.part', kept)     # only when all of them are whole
    for file in sorted(os.listdir(kept)):
        shutil.copyfile(f'{kept}/{file}', f'{out}/{file}')


def main(app, build, out):
    with open(f'{app}/Contents/Resources/parts/licences/Source-code.txt', encoding='utf-8') as f:
        text = f.read()
    archives = wanted(text)
    if not archives or os.listdir(out):
        raise ValueError('the list names no archive' if not archives else f'{out} is not empty')
    there = {sha256(file): file for pattern in ('*', 'app-*/*') for file in glob.glob(f'{build}/{pattern}') if re.search(r'\.(zip|tar\.\w+)$', file)}
    for address, checksum in archives:
        file = f'{out}/{name(address)}'
        if checksum.startswith('h1:'):
            from_go(address, checksum, file)
        elif checksum in there:
            shutil.copyfile(there[checksum], file)
        else:
            subprocess.run([f'{ROOT}/app/fetch_source.sh', file, checksum, address], check=True)
    if 'Mono' in text:
        mono(out, f'{build}/mono-sources')
    with open(f'{out}/Source-README.txt', 'w', encoding='utf-8') as f:
        f.write(text.rstrip() + '\n\nThe files beside this one\n\n' + ''.join(f'{sha256(f"{out}/{file}")}  {file}\n' for file in sorted(os.listdir(out)) if file != 'Source-README.txt'))


if __name__ == '__main__':
    main(*sys.argv[1:])
