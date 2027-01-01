"""Readers for the containers that peel.py opens. They read bytes only: nothing from a package is ever run.

Every number that comes from a file is checked against the file's size and a fixed limit before it is used, and a
file that does not have the expected shape gives FormatError, never a guess.

    advinst_entries, advinst_extract    the file table of an Advanced Installer package (ADVINSTSFX)
    inno_script, script_plan            what the [Code] script in an Inno Setup installer says about its archives
    CompoundFile, msi_paths, msi_cabinets   the tables of a Windows Installer package (MSI)
    freearc_encrypted                   whether a FreeArc archive asks for a password
    original_name                       the name a program gives itself in its version block
    password_in                         the password that a text file beside an archive gives for it"""
import array, fnmatch, itertools, lzma, os, re, struct, zlib


class FormatError(Exception):
    """A file did not have the shape the reader expected."""


def read_at(f, offset, size, limit=64 << 20):
    if offset < 0 or size < 0 or size > limit:
        raise FormatError('a size that cannot be right')
    f.seek(offset)
    data = f.read(size)
    if len(data) != size:
        raise FormatError('it ends too early')
    return data


def u16(data, at):
    return struct.unpack_from('<H', data, at)[0]


def u32(data, at):
    return struct.unpack_from('<I', data, at)[0]


# -- Text files beside an archive -------------------------------------------------------------------------------

LABEL = re.compile('(?i)(?:password|passcode|passwort|pass|pwd|\u5bc6\u7801)(?:\\s+is)?\\s*[:=\uff1a]\\s*(\\S.*)$')


def decode_text(data):
    for mark, encoding in ((b'\xef\xbb\xbf', 'utf-8-sig'), (b'\xff\xfe', 'utf-16'), (b'\xfe\xff', 'utf-16')):
        if data.startswith(mark):
            return data.decode(encoding, 'replace')
    try:
        return data.decode('utf-8')
    except UnicodeDecodeError:
        return data.decode('cp1252', 'replace')


def password_in(note, data, archive):
    """(password meant for this very archive or None, [passwords the note gives for everything]).

    A line "<archive name>: <password>" is for that archive, and the name may have * in it. Else a line
    "Password: <password>" counts, and in a file called Password.txt also a line that stands there alone."""
    lines = [line.strip() for line in decode_text(data[:65536]).splitlines()]
    lines = [line for line in lines if line and line.isprintable()]
    general = []
    for line in lines:
        name, sign, value = line.partition(':')
        if sign and value.strip() and '.' in name and fnmatch.fnmatchcase(archive.lower(), name.strip().lower()):
            return value.strip(), []
        label = LABEL.search(line)
        if label:
            value = label.group(1).strip()
            if len(value) > 2 and value[0] == value[-1] and value[0] in '"\'':
                value = value[1:-1]
            if len(value) <= 128 and value not in general:
                general.append(value)
    if not general and len(lines) == 1 and len(lines[0]) <= 128 and re.match(r'(?i)pass', os.path.basename(note)):
        general.append(lines[0])
    return None, general


# -- Advanced Installer ------------------------------------------------------------------------------------------

ADVINST = b'ADVINSTSFX'
ADVINST_FOOTER = 0x46   # with the ten bytes of the mark, which end the file


def advinst_entries(path):
    """[{'name', 'offset', 'size', 'flipped'}]: the files at the end of an Advanced Installer package."""
    size = os.path.getsize(path)
    with open(path, 'rb') as f:
        foot = read_at(f, size - ADVINST_FOOTER, ADVINST_FOOTER)
        if not foot.endswith(ADVINST):
            raise FormatError('no ADVINSTSFX at its end')
        count, at = u32(foot, 4), u32(foot, 0x10)
        if not 0 < count <= 4096:
            raise FormatError('a file count that cannot be right')
        out, names = [], set()
        for _ in range(count):
            _, _, flag, length, offset, letters = struct.unpack('<6I', read_at(f, at, 24))
            if flag not in (0, 2):
                raise FormatError(f'a kind of file ({flag}) that is not known')
            if not 0 < letters <= 1024 or offset + length > size:
                raise FormatError('a file outside the package')
            name = read_at(f, at + 24, letters * 2).decode('utf-16-le', 'replace').rstrip('\0')
            name = re.split(r'[\\/]', name)[-1]  # only the name: these packages are flat
            if name in ('', '.', '..') or not name.isprintable() or name.lower() in names:
                raise FormatError('a file name that cannot be used')
            names.add(name.lower())
            out.append({'name': name, 'offset': offset, 'size': length, 'flipped': flag == 2})
            at += 24 + letters * 2
    return out


def advinst_extract(path, entry, to):
    """Copy one file out. The first 0x200 bytes of a flipped one were stored with every bit turned over."""
    with open(path, 'rb') as f, open(to, 'xb') as out:
        f.seek(entry['offset'])
        left = entry['size']
        if entry['flipped']:
            first = f.read(min(left, 0x200))
            out.write(bytes(b ^ 0xff for b in first))
            left -= len(first)
        while left:
            part = f.read(min(left, 1 << 20))
            if not part:
                raise FormatError('it ends too early')
            out.write(part)
            left -= len(part)


# -- Inno Setup --------------------------------------------------------------------------------------------------

INNO_MARK = b'Inno Setup Setup Data ('
INNO_LOOK, INNO_HEADER = 256 << 20, 128 << 20


def _inno_marks(f, size):
    """Places of the setup data's version text. The loader program holds the same text, so there may be several."""
    before, at = b'', 0
    while at < min(size, INNO_LOOK):
        part = f.read(1 << 20)
        if not part:
            return
        data, start = before + part, -1
        while (start := data.find(INNO_MARK, start + 1)) >= 0:
            yield at - len(before) + start
        before = data[-(len(INNO_MARK) - 1):]
        at += len(part)


def _inno_header(f, at, size):
    """The first compressed block after the version text, or None when no block with right checksums is there."""
    if at + 73 > size:
        return None
    head = read_at(f, at + 64, 9)
    length = u32(head, 4)
    if zlib.crc32(head[4:]) != u32(head, 0) or length > min(64 << 20, size - at - 73):
        return None
    stored, raw = read_at(f, at + 73, length), bytearray()
    for i in range(0, length, 4100):
        chunk = stored[i + 4:i + 4100]
        if not chunk or zlib.crc32(chunk) != u32(stored, i):
            return None
        raw += chunk
    if head[8] == 0:
        return bytes(raw)
    if len(raw) < 6 or raw[0] >= 225:
        return None
    lc, lp, pb = raw[0] % 9, raw[0] // 9 % 5, raw[0] // 45
    try:
        return lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=[{
            'id': lzma.FILTER_LZMA1, 'dict_size': max(4096, min(u32(raw, 1), 256 << 20)), 'lc': lc, 'lp': lp, 'pb': pb}
        ]).decompress(bytes(raw[5:]), INNO_HEADER)
    except (lzma.LZMAError, ValueError):
        return None


def _inno_headers(path):
    size = os.path.getsize(path)
    with open(path, 'rb') as f:
        for at in list(itertools.islice(_inno_marks(f, size), 16)):
            if header := _inno_header(f, at, size):
                yield header


def inno_script(path):
    """The compiled [Code] script of an Inno Setup installer (4.0.9 and later), or b'' when it has none that can be read."""
    for header in _inno_headers(path):
        start = -1
        while (start := header.find(b'IFPS', start + 1)) >= 4:
            length = u32(header, start - 4)
            if 28 <= length <= len(header) - start:
                return header[start:start + length]
    return b''


SEVEN_ZIP = re.compile(rb'(?<![\w.])x(?: +(?:-[a-z]+)?(?:"[^"\x00-\x1f]*"|[^\s"\x00-\x1f]+))+', re.I)


def inno_unpacks(path):
    """What it lets 7-Zip unpack into the player's own folders after it has installed the game, by the words in its [Run] section:
    [(the archive in the game's folder, Inno Setup's name of the player's folder, the folder below that)]."""
    found = []
    for header in _inno_headers(path):
        for match in (m for text in (header, header[::2], header[1::2]) for m in SEVEN_ZIP.finditer(text)):    # its letters have 8 or 16 bits
            words = [w.replace('"', '') for w in re.findall(r'(?:[^\s"]|"[^"]*")+', match.group().decode('cp1252', 'replace'))][1:]
            target = next((m for w in words if (m := re.fullmatch(r'(?i)-o\{(userdocs|userappdata|localappdata)\}\\?(.*)', w))), None)
            archive = next((m for w in words if (m := re.fullmatch(r'(?i)\{app\}\\(.+\.(?:zip|7z))', w))), None)
            if target and archive and (step := (archive[1], target[1].lower(), target[2].strip('\\'))) not in found:
                found.append(step)
    return found


def script_strings(code):
    """The text constants of a compiled script, in order. Each has its length before it, so its ends are certain."""
    found = []
    for match in re.finditer(rb'(?=([\x01-\xff][\x00-\x03]\x00\x00)[\x20-\x7e])', code):
        at, length = match.start() + 4, u32(match.group(1), 0)
        for step, encoding in ((1, 'latin-1'), (2, 'utf-16-le')):
            raw = code[at:at + length * step]
            if len(raw) < length * step:
                continue
            words = raw.decode(encoding, 'replace')
            if words.isascii() and words.isprintable():
                found.append((at, at + len(raw), words))
                break
    out, end = [], 0
    for start, stop, words in found:  # nothing inside another
        if start >= end:
            out.append(words)
            end = stop
    return out


ARCHIVE_NAME = re.compile(r'(?i)^(?:\{(?:src|app|tmp|code:[^}]*)\}\\)?([^\\{}:*?"<>|]+\.[a-z0-9]{1,10})$')
SCRATCH = ('temp', '_temp', 'tmp', '_tmp')


def own_words(calls, side, at, plain):
    """({archive: word}, side, at) when at this distance from its name every archive has a plain word of its own, always the same."""
    words = {}
    for call in calls:
        near = call[side][::-1] if side == 1 else call[side]
        if at >= len(near) or not plain(near[at]) or words.setdefault(call[0], near[at]) != near[at]:
            return None
    return (words, side, at) if len(set(words.values())) == len(words) else None


def script_plan(strings, names):
    """What the script says about the archives in `names`: {'password', 'places': {name: [folder, ...]}, 'unsure'}.

    An unpacking call is the archive's name with its folder on one side of it, in every call the same one; the password
    may be on the other. Names without a folder on either side are a list, such as the one for the sizes. The password
    is the one plain word that every call has; with one call only, or with several such words, there is none. When each
    archive has a word of its own instead, always at the same distance from its name, those are in `passwords`. `places`
    has the folders under the game's own ('' for itself), and `unsure` the names whose folder is not clear."""
    names = {name.lower() for name in names}
    found = []
    for i, words in enumerate(strings):
        match = ARCHIVE_NAME.match(words)
        if match and (match.group(1).lower() in names or re.match(r'(?i)\{(?:src|code:[^}]*)\}', words)):
            found.append((i, match.group(1).lower()))
    plan = {'password': None, 'places': {}, 'unsure': []}

    def folders(words):
        out = []
        for word in words:
            match = re.match(r'(?i)^\{app\}\\?(.*)$', word)
            inside = match and match.group(1).strip('\\').replace('\\', '/')
            if match and inside.lower() not in SCRATCH and not re.search(r'\.[A-Za-z]\w{0,4}$', inside) and '{' not in inside and '..' not in inside.split('/') and inside not in out:
                out.append(inside)
        return [f for f in out if f] or out

    calls = []
    for n, (i, name) in enumerate(found):
        after = strings[i + 1:min(found[n + 1][0] if n + 1 < len(found) else i + 9, i + 9)]
        before = strings[max(found[n - 1][0] + 1 if n else 0, i - 8):i]
        if folders(before) or folders(after):
            calls.append((name, before, after))
    if not calls:
        plan['unsure'] = [name for name in names if any(name == other for _, other in found)] if any(folders(strings)) else []
        return plan

    def plain(word):
        return len(word) > 1 and not re.search(r'[\\{}\s]|\.[a-z0-9]{1,4}$', word, re.I)

    def shared(side):
        return {w for w in set(calls[0][side]).intersection(*(call[side] for call in calls[1:])) if plain(w)}

    if len(calls) > 1 and len(shared(1) | shared(2)) == 1:
        plan['password'] = next(iter(shared(1) | shared(2)))
    elif len({call[0] for call in calls}) > 2 and not shared(1) | shared(2):
        ways = [way for way in (own_words(calls, side, at, plain) for side in (1, 2) for at in range(8)) if way]
        if len(ways) == 1:
            plan['passwords'], side, at = ways[0]
            # So the shape of a call is known: its folder is the nearest one on that side, and others belong to what the script does in between.
            calls = [(name, *([w for w in words if folders([w])][-1:] if n == 1 else [w for w in words if folders([w])][:1] for n, words in ((1, before), (2, after)))) for name, before, after in calls]
            calls = [(name, before if side == 1 else [], after if side == 2 else []) for name, before, after in calls]
    sides = [side for side in (1, 2) if all(folders(call[side]) for call in calls)]     # at one end of the calls the other side has none
    for call in calls:
        name = call[0]
        if name not in names:
            continue
        ways = [folders(call[side]) for side in sides or (1, 2)]
        if len(ways) == 2 and ways[0] != ways[1] and any(way not in ([], ['']) for way in ways):
            plan['unsure'].append(name)
        place = plan['places'].setdefault(name, [])
        place += [f for f in (ways[0] or ways[-1]) if f not in place]
    for name, place in plan['places'].items():
        plan['places'][name] = [f for f in place if f] or ['']
    return plan


# -- InstallShield -----------------------------------------------------------------------------------------------

def installshield_groups(path):
    """What an InstallShield header (version 6 to 16) puts into the game's folder: [{'name', 'target', 'languages', 'packed', 'loose'}].

    `target` is the group's folder under the game's own, `languages` its Windows language numbers (none: for all),
    `packed` [(name, size)] of its files in the cabinets and `loose` [(name, place on the disc, size)] of those that
    lie beside them. Groups for the installer's own use are left out."""
    with open(path, 'rb') as f:
        data = f.read(64 << 20)
    if data[:4] != b'ISc(' or len(data) < 0x400:
        raise FormatError('not an InstallShield header')
    version, base = struct.unpack_from('<I4xI', data, 4)
    major = version >> 12 & 15 if version >> 24 == 1 else (version & 0xffff) // 100
    if not 6 <= major <= 16:
        raise FormatError(f'InstallShield {major}')

    def number(at, kind='<I'):
        return struct.unpack_from(kind, data, base + at)[0]

    def text(at):
        end = data.index(b'\0', base + at)
        return data[base + at:end].decode('cp1252', 'replace')

    table, folders, count = number(0x0c), number(0x1c), number(0x28)
    records = table + number(0x2c)
    if folders > 100000 or count > 100000:
        raise FormatError('too many files')

    def files(first, last):
        packed, loose = [], []
        for i in range(first, last + 1):
            at = records + i * 0x57
            flags, size, start = number(at, '<H'), number(at + 2, '<Q'), number(at + 18, '<Q')
            if flags & 8:       # a place that holds nothing
                continue
            folder = number(at + 0x3e, '<H')
            name = '/'.join(p for p in (text(table + number(table + 4 * folder)) if folder < folders else '', text(table + number(at + 0x3a))) if p).replace('\\', '/')
            (packed if start else loose).append((name, size))
        return packed, loose

    groups, seen = [], set()
    for slot in range(71):
        link = number(0x3e + 4 * slot)
        while link:
            if link in seen:
                raise FormatError('a list that never ends')
            seen.add(link)
            at, link = number(link + 4), number(link + 8)
            first, last = number(at + 0x16), number(at + 0x1a)
            if first > last or last >= count:       # no files of its own
                continue
            target = re.fullmatch(r'<([A-Z0-9_]+)>((?:\\[^<>]*)?)', text(number(at + 0x3a)))
            if not target:
                raise FormatError('a group without a folder')
            if target.group(1) != 'TARGETDIR':
                continue
            packed, loose = files(first, last)
            source = text(number(at + 0x1e)).replace('\\', '/').strip('/')
            groups.append({'name': text(number(at)), 'target': target.group(2).strip('\\').replace('\\', '/'), 'packed': packed,
                           'languages': {int(n, 16) for n in text(number(at + 0x26)).split(';') if re.fullmatch(r'[0-9a-fA-F]{4}', n)},
                           'loose': [(name, f'{source}/{name}' if source else name, size) for name, size in loose]})
    return groups


def in_one_language(groups):
    """The groups for all languages and those for one: English when there is any, else the one that comes first."""
    spoken = [n & 0x3ff for g in groups for n in sorted(g['languages'])]
    chosen = 9 if 9 in spoken else spoken[0] if spoken else None
    return [g for g in groups if not g['languages'] or chosen in {n & 0x3ff for n in g['languages']}]


# -- FreeArc -----------------------------------------------------------------------------------------------------

# Reflected CRC-32 polynomials. FitGirl's modified unarc.dll uses the second, and that of some releases of 2016 the third.
FREARC_CRC_POLYS = {'ieee': 0xEDB88320, 'fitgirl': 0x0895171B, 'of-2016': 0x8E092638}


def _crc32_reflected(data, poly):
    crc = 0xFFFFFFFF
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (poly if crc & 1 else 0)
    return crc ^ 0xFFFFFFFF


def freearc_poly(tail):
    """Which CRC-32 polynomial a FreeArc archive's footer descriptor uses: a name from FREARC_CRC_POLYS, or None.
    `tail` is the archive's last 4096 bytes, or more (the footer descriptor is the last ArC\\x01 block)."""
    if not tail:
        return None
    at = tail.rfind(b'ArC\x01')
    if at < 0 or len(tail) - at < 8:
        return None
    raw = tail[at:]
    stored = int.from_bytes(raw[-4:], 'little')
    for name, poly in FREARC_CRC_POLYS.items():
        if _crc32_reflected(raw[:-4], poly) == stored:
            return name
    return None


def freearc_crc_poly(path):
    """freearc_poly for an archive file, reading only its last 4096 bytes."""
    try:
        size = os.path.getsize(path)
        with open(path, 'rb') as f:
            f.seek(max(size - 4096, 0))
            return freearc_poly(f.read(4096))
    except OSError:
        return None


def freearc_encrypted(path):
    """Whether the method texts at either end of a FreeArc archive name a cipher."""
    with open(path, 'rb') as f:
        data = f.read(8192)
        f.seek(max(os.path.getsize(path) - (64 << 10), 0))
        data += f.read()
    return bool(re.search(rb'(?:aes|blowfish|twofish|serpent)(?:-\d+)?/(?:ctr|cfb)', data))


# -- Programs ----------------------------------------------------------------------------------------------------

def original_name(path):
    """The .exe name in a program's version block (OriginalFilename), or None."""
    key, look = 'OriginalFilename'.encode('utf-16-le'), 256 << 20
    with open(path, 'rb') as f:
        before, seen = b'', 0
        while seen < look:
            part = f.read(1 << 20)
            if not part:
                return None
            data = before + part
            at = data.find(key)
            if at >= 0:
                value = (data[at + len(key):] + f.read(1024))[:1024]
                name = value[:len(value) & ~1].decode('utf-16-le', 'replace').lstrip('\0').split('\0')[0].strip()
                return name if re.fullmatch(r'(?i)[^\\/:*?"<>|\x00-\x1f]{1,100}\.exe', name) else None
            before, seen = data[-len(key):], seen + len(part)
    return None


# -- MSI: a compound file whose streams are tables ---------------------------------------------------------------

LETTERS = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._'
END = 0xfffffff0        # sector numbers from here on mean "none"
MOST_SECTORS = 8 << 20  # 4 GiB in the usual 512-byte sectors


def stream_name(raw):
    """Windows Installer packs two letters of a stream's name into one character. Tables start with '!'."""
    out = []
    for (code,) in struct.iter_unpack('<H', raw):
        if 0x3800 <= code < 0x4800:
            out += [LETTERS[(code - 0x3800) & 63], LETTERS[(code - 0x3800) >> 6]]
        elif 0x4800 <= code < 0x4840:
            out.append(LETTERS[code - 0x4800])
        else:
            out.append('!' if code == 0x4840 else chr(code))
    return ''.join(out)


class CompoundFile:
    """Reads single streams of an OLE compound file. The file itself may be large: only its index is kept."""

    def __init__(self, path):
        self.f = open(path, 'rb')
        try:
            self._open(os.path.getsize(path))
        except BaseException:
            self.f.close()
            raise

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.f.close()

    def _open(self, size):
        head = read_at(self.f, 0, 512)
        if head[:8] != b'\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1' or (u16(head, 30), u16(head, 32)) not in ((9, 6), (12, 6)):
            raise FormatError('not a compound file')
        self.sector, self.count = 1 << u16(head, 30), size >> u16(head, 30)
        if self.count > MOST_SECTORS:
            raise FormatError('it is too large')
        self.cutoff = u32(head, 56)
        tables, at = list(struct.unpack_from('<109I', head, 76)), u32(head, 68)
        for _ in range(self.count):
            if at >= END:
                break
            more = struct.unpack(f'<{self.sector // 4}I', self._sector(at))
            tables += more[:-1]
            at = more[-1]
        self.next = array.array('I')
        for at in tables:
            if at < END:
                self.next.frombytes(self._sector(at))
        directory = self._chain(u32(head, 48), 64 << 20)
        self.small_next, self.small, self.streams = array.array('I'), b'', {}
        for i in range(0, len(directory) - 127, 128):
            entry = directory[i:i + 128]
            letters, kind = u16(entry, 64), entry[66]
            start, length = u32(entry, 116), u32(entry, 120)
            if i == 0:
                self.small = self._chain(start, 256 << 20)[:length]
                self.small_next.frombytes(self._chain(u32(head, 60), 16 << 20))
            elif kind == 2 and 2 <= letters <= 64 and not letters % 2:
                self.streams[stream_name(entry[:letters - 2])] = (start, length)

    def _sector(self, at):
        if at >= self.count:
            raise FormatError('a part outside the file')
        return read_at(self.f, (at + 1) * self.sector, self.sector)

    def _chain(self, at, limit):
        parts, total = [], 0
        while at < END:
            if at >= len(self.next) or total > limit:
                raise FormatError('a chain that does not end')
            parts.append(self._sector(at))
            total += self.sector
            at = self.next[at]
        return b''.join(parts)

    def read(self, name, limit=32 << 20):
        start, length = self.streams.get(name, (END, 0))
        if length > limit:
            raise FormatError('a table that is too large')
        if not length:
            return b''
        if length >= self.cutoff:
            data = self._chain(start, limit)
        else:
            parts, at = [], start
            while at < END:
                if at >= len(self.small_next) or len(parts) > limit >> 6:
                    raise FormatError('a chain that does not end')
                parts.append(self.small[at * 64:at * 64 + 64])
                at = self.small_next[at]
            data = b''.join(parts)
        if len(data) < length:
            raise FormatError('it ends too early')
        return data[:length]


def _msi_strings(pool, data):
    """The shared texts of a package, and how many bytes a reference to one takes."""
    if len(pool) < 4:
        raise FormatError('no texts')
    codepage, wide = u16(pool, 0), u16(pool, 2) & 0x8000
    encoding = 'utf-8' if codepage == 65001 else 'cp1252'
    out, at, i = [''], 0, 4
    while i + 4 <= len(pool):
        length, uses = struct.unpack_from('<2H', pool, i)
        i += 4
        if not length and uses and i + 4 <= len(pool):  # longer than 64 KiB: the length is in the next place
            length = u32(pool, i)
            i += 4
        out.append(data[at:at + length].decode(encoding, 'replace'))
        at += length
    return out, 3 if wide else 2


def _msi_rows(raw, kinds, strings, reference):
    """A table is stored column after column."""
    widths = [2 if kind & ~0x7000 == 0x900 else reference if kind & 0x800 else 4 if kind & 0xff == 4 else 2 for kind in kinds]
    count, at, columns = len(raw) // sum(widths), 0, []
    for kind, width in zip(kinds, widths):
        cells = [int.from_bytes(raw[i:i + width], 'little') for i in range(at, at + count * width, width)]
        if kind & 0x800 and kind & ~0x7000 != 0x900:
            cells = [strings[c] if c < len(strings) else '' for c in cells]
        elif not kind & 0x800:
            cells = [c - (1 << width * 8 - 1) if c else 0 for c in cells]
        columns.append(cells)
        at += count * width
    return list(zip(*columns))


def _msi_tables(path, wanted):
    """{table: its rows, with only the columns asked for}. A package need not have every table."""
    with CompoundFile(path) as package:
        strings, reference = _msi_strings(package.read('!_StringPool'), package.read('!_StringData'))
        layout = {}
        for table, number, name, kind in _msi_rows(package.read('!_Columns'), (0x840, 0x102, 0x840, 0x102), strings, reference):
            layout.setdefault(table, []).append((number, name, kind & 0xffff))

        def rows(table, *wanted):
            columns = sorted(layout.get(table, []))
            if not columns:
                return []
            names = [name for _, name, _ in columns]
            if not set(wanted) <= set(names):
                raise FormatError(f'an unusual {table} table')
            picked = [names.index(name) for name in wanted]
            return [tuple(row[i] for i in picked) for row in _msi_rows(package.read('!' + table), [kind for _, _, kind in columns], strings, reference)]

        return {table: rows(table, *columns) for table, columns in wanted.items()}


def msi_cabinets(path):
    """The names (small letters) of the cabinets that hold a package's files, whether inside it or beside it."""
    rows = _msi_tables(path, {'Media': ('Cabinet',)})['Media']
    return {name.lstrip('#').lower() for name, in rows if name}


def msi_paths(path):
    """{file's key: its path in the game's folder}: what a package calls its files, which are packed under their keys."""
    tables = _msi_tables(path, {'Directory': ('Directory', 'Directory_Parent', 'DefaultDir'), 'Component': ('Component', 'Directory_'),
                                'File': ('File', 'Component_', 'FileName')})
    above = {key: (parent, place) for key, parent, place in tables['Directory']}
    where, files = dict(tables['Component']), tables['File']

    def folder(key):
        parts = []
        while key in above and len(parts) < 64 and key != 'TARGETDIR' and not re.fullmatch(r'ProgramFiles(64)?Folder', key):
            parent, place = above[key]
            place = place.split(':')[0].split('|')[-1]
            if place not in ('', '.'):
                parts.append(place)
            if parent == key:
                break
            key = parent
        return parts[::-1]

    out = {}
    for key, component, name in files:
        parts = folder(where.get(component, '')) + [name.split('|')[-1] or key]
        if key and all(p not in ('', '.', '..') and not re.search(r'[\\/\0]', p) for p in parts):
            out[key] = '/'.join(parts)
    return out
