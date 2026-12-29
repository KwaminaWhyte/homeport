"""Microsoft's Visual C++ libraries for a game that came without them, out of the free package that installs them
(vcredist_x86.exe or vcredist_x64.exe, 2005 to 2010). The package lies in the game's folder or beside it, and is unpacked, never run."""
import os, re, shutil, struct, tempfile, zipfile

import peel

PACKAGE = re.compile(r'(?i)^vc_?redist.*\.exe$')
LAYER = re.compile(r'(?i)^(?:vc_?red.*\.(?:cab|msi|exe)|vcredi~\d\.exe|.*microsoft_vc\d+_.*\.msm)$')   # what lies inside one another in it
MOST = 12                       # packages to look into
LARGEST = 64 << 20
X86, X64 = 0x14c, 0x8664        # what the header of a program for 32 and for 64 bits says


def packages(work, *places):
    """The packages in the first place (a folder or a .zip), at any depth, and right inside the others."""
    found = []
    if places and os.path.isfile(places[0]) and zipfile.is_zipfile(places[0]):
        with zipfile.ZipFile(places[0]) as z:
            inside = [i for i in z.infolist() if PACKAGE.match(os.path.basename(i.filename)) and i.file_size <= LARGEST][:MOST]
            for at, info in enumerate(inside):
                found.append(os.path.join(work, f'{at}-{os.path.basename(info.filename)}'))
                with z.open(info) as f, open(found[-1], 'wb') as out:
                    shutil.copyfileobj(f, out)
    for i, place in enumerate(places):
        if not os.path.isdir(place):
            continue
        for folder, _, names in os.walk(place):
            found += [os.path.join(folder, n) for n in sorted(names) if PACKAGE.match(n)]
            if i:
                break
    good = (p for p in dict.fromkeys(map(os.path.realpath, found)) if os.path.isfile(p) and os.path.getsize(p) <= LARGEST)
    return list(good)[:MOST]


def library(path, machine=X86):
    """(the name a DLL for that kind of program gives itself, its version), or None. Its file name in a package says neither for certain."""
    if os.path.getsize(path) > LARGEST:
        return None
    with open(path, 'rb') as f:
        data = f.read()
    try:
        at = struct.unpack_from('<I', data, 0x3c)[0]
        if data[:2] != b'MZ' or data[at:at + 4] != b'PE\0\0' or struct.unpack_from('<H', data, at + 4)[0] != machine:
            return None
        count, optional = struct.unpack_from('<H', data, at + 6)[0], struct.unpack_from('<H', data, at + 20)[0]
        sections = [struct.unpack_from('<4I', data, at + 24 + optional + 40 * i + 8) for i in range(count)]  # size, address, size and place in the file

        def place(address):
            return next(address - start + raw for size, start, stored, raw in sections if start <= address < start + max(size, stored))
        name = place(struct.unpack_from('<I', data, place(struct.unpack_from('<I', data, at + 24 + (112 if machine == X64 else 96))[0]) + 12)[0])
        name = data[name:data.index(b'\0', name)].decode('ascii').lower()
    except (struct.error, StopIteration, ValueError):
        return None
    version = data.find(b'\xbd\x04\xef\xfe')
    return name, struct.unpack_from('<2I', data, version + 8) if 0 <= version <= len(data) - 16 else (0, 0)


def take(wanted, found, work, active=None, machine=X86):
    """{library: (its file, the package it came from)} for the names in `wanted` (msvcr90.dll) that the packages have."""
    wanted, best = {w.lower() for w in wanted}, {}
    peeler = peel.Peeler(work, active=active)
    for package in found:
        layers = [package]
        for _ in range(4):
            inside = []
            for path in layers:
                item = peel.Item(path, os.path.basename(path), os.path.getsize(path), '7z')
                out = peeler.folder('runtime')
                try:
                    peeler._archive(item, out)
                    peeler.settle(out, item)
                except peel.Stop:
                    continue
                for folder, _, names in os.walk(out):
                    for name in names:
                        path = os.path.join(folder, name)
                        if LAYER.match(name):
                            inside.append(path)
                        elif (this := library(path, machine)) and this[0] in wanted and (this[0] not in best or this[1] > best[this[0]][0]):
                            best[this[0]] = this[1], path, os.path.basename(package)
            layers = inside
    return {name: (path, package) for name, (_, path, package) in best.items()}


class Runtimes:
    """What the packages in and beside a copy can add to it."""
    def __init__(self, work, place, original, active=None):
        self.work, self.active, self.known = work, active, {}
        self.places = place, os.path.dirname(os.path.abspath(original))

    def of(self, found):
        """The libraries that a program's findings miss and a package here has."""
        machine = X64 if any(f['kind'] == 'processor' and f['what'] == '64-bit x86' for f in found) else X86
        known = self.known.setdefault(machine, {})
        lacking = {n for f in found if f['kind'] == 'runtime' and f['state'] == 'missing' for n in f.get('libraries', ())}
        if new := lacking - known.keys():
            work = tempfile.mkdtemp(prefix='runtimes-', dir=self.work)
            known.update(dict.fromkeys(new), **take(new, packages(work, *self.places), work, self.active, machine))
        return {n: known[n] for n in sorted(lacking) if known[n]}

    def findings(self, survey):
        """`survey`, with what a package brings no longer missing."""
        def look(path):
            found = survey(path)
            here = self.of(found)
            for f in found:
                if f['kind'] == 'runtime' and here and set(f.get('libraries', ())) <= here.keys():
                    f.update(state='partly', more=f'Homeport takes them out of {here[f["libraries"][0]][1]}')
            return found
        return look

    def bring(self, found, exe, root, game):
        """Copies them into the game's folder, beside where its program was. Returns the files, for the converter."""
        beside, brought = os.path.join(game, os.path.relpath(os.path.dirname(exe), root)), []
        for name, (path, _) in self.of(found).items():
            os.makedirs(beside, exist_ok=True)
            brought.append(shutil.copyfile(path, os.path.join(beside, name)))
        return brought
