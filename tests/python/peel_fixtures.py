"""Small packages made in Python for tests/python/test_peel.py, and stand-ins for the free tools that open them."""
import base64, json, lzma, os, struct, sys, zlib


def program(size=4096, dll=False, name=None, more=b''):
    """A Windows program with a right header and nothing in it to run. `name` goes into a version block."""
    head = bytearray(b'MZ' + b'\0' * 126)
    struct.pack_into('<I', head, 0x3c, 128)
    head += b'PE\0\0' + struct.pack('<HHIIIHH', 0x14c, 1, 0, 0, 0, 224, 0x2102 if dll else 0x102) + b'\0' * 256
    if name:
        head += 'OriginalFilename'.encode('utf-16-le') + b'\0' * 4 + name.encode('utf-16-le') + b'\0\0'
    return bytes(head) + more + b'\x90' * max(size - len(head) - len(more), 0)


def parts(carried=b'', text=b'', resources=b''):
    """A program with a table of its parts: code that holds `text`, resources, and `carried` behind its end, where installers keep their archive."""
    head = bytearray(program(512)[:512])
    struct.pack_into('<H', head, 128 + 6, 2)
    for n, (name, start) in enumerate(((b'.text', 512), (b'.rsrc', 1024))):
        struct.pack_into('<8s4I', head, 128 + 24 + 224 + 40 * n, name, 512, 0x1000 * (n + 1), 512, start)
    return bytes(head) + text.ljust(512, b'\x90') + resources.ljust(512, b'\0') + carried


def lha(name='\u30b2\u30fc\u30e0.exe'):
    """The first header of an LHA archive, with a Japanese name as Windows wrote it."""
    words = name.encode('cp932')
    return bytes([22 + len(words), 0]) + b'-lh5-' + b'\0' * 14 + bytes([len(words)]) + words + b'\0' * 40


def cabinet():
    return b'MSCF' + b'\0' * 32


def advinst(files):
    """{name: (bytes, whether its start is turned over)} as an Advanced Installer package."""
    out, table = program(1024), b''
    for name, (data, flipped) in files.items():
        stored = bytes(b ^ 0xff for b in data[:0x200]) + data[0x200:] if flipped else data
        table += struct.pack('<6I', 0, 0, 2 if flipped else 0, len(data), len(out), len(name)) + name.encode('utf-16-le')
        out += stored
    foot = struct.pack('<6I', len(out) + len(table), len(files), 100, 0, len(out), 1024) + b'0' * 32 + struct.pack('<I', 0x221a)
    return out + table + foot + b'ADVINSTSFX'


def script(strings, noise=b'\x01\x02\x07Zq'):
    """A compiled script with these text constants, each behind its length and beside bytes that look like letters."""
    code = b'IFPS\x17\0\0\0' + b'\0' * 24
    for words in strings:
        code += b'\x09\0' + noise + b'\0\0\0' + struct.pack('<I', len(words)) + words.encode('latin-1') + b'AB\0'
    return code


def installshield(groups, version=0x1009500):
    """The header of an InstallShield disc: [(name, target, source on the disc, languages, [(folder, file, size, whether it is in a cabinet)])]."""
    texts, words = bytearray(b'\0'), {'': 0}
    base, files = 0x200, [f + (g,) for g, (_, _, _, _, inside) in enumerate(groups) for f in inside]
    folders = sorted({f[0] for f in files} | {''})
    lists = 0x3e + 71 * 4 * 2
    records = lists + len(groups) * (12 + 0x3e)
    table = records + 4 * len(folders)      # folder names' places, then the files, then all texts

    def say(text):
        if text not in words:
            words[text] = len(texts)
            texts.extend(text.encode('cp1252') + b'\0')
        return table + len(files) * 0x57 + words[text]

    out = bytearray(table + len(files) * 0x57)
    struct.pack_into('<I', out, 0x0c, records)
    struct.pack_into('<I', out, 0x1c, len(folders))
    struct.pack_into('<II', out, 0x28, len(files), table - records)
    for i, folder in enumerate(folders):
        struct.pack_into('<I', out, records + 4 * i, say(folder) - records)
    for i, (folder, name, size, packed, _) in enumerate(files):
        struct.pack_into('<HQQQ', out, table + i * 0x57, 4 if packed else 0, size, size, 0x200 if packed else 0)
        struct.pack_into('<IH', out, table + i * 0x57 + 0x3a, say(name) - records, folders.index(folder))
    for g, (name, target, source, languages, inside) in enumerate(groups):
        link, at = lists + g * 12, lists + len(groups) * 12 + g * 0x3e
        struct.pack_into('<III', out, link, say(name), at, link + 12 if g % 2 == 0 and g + 1 < len(groups) else 0)
        if g % 2 == 0:
            struct.pack_into('<I', out, 0x3e + 4 * (g + 3), link)
        mine = [i for i, f in enumerate(files) if f[4] == g] or [1, 0]
        struct.pack_into('<I', out, at, say(name))
        struct.pack_into('<IIIII', out, at + 0x16, mine[0], mine[-1], say(source), 0, say(languages))
        struct.pack_into('<I', out, at + 0x3a, say(target))
    head = b'ISc(' + struct.pack('<III', version, 0, base)
    return (head.ljust(base, b'\0') + bytes(out) + bytes(texts)).ljust(0x500, b'\0')


def inno(code=b'', compressed=True, terms=b''):
    """An Inno Setup installer as far as its first block, which holds the script."""
    header = b''.join(struct.pack('<I', len(t)) + t for t in (b'Game', b'Game 1.0')) + struct.pack('<I', len(code)) + code + (struct.pack('<I', len(terms)) + terms if terms else b'') + b'\0' * 64
    if compressed:
        spec = {'id': lzma.FILTER_LZMA1, 'dict_size': 1 << 16, 'lc': 3, 'lp': 0, 'pb': 2}
        header = b'\x5d' + struct.pack('<I', 1 << 16) + lzma.compress(header, format=lzma.FORMAT_RAW, filters=[spec])
    stored = b''.join(struct.pack('<I', zlib.crc32(header[i:i + 4096])) + header[i:i + 4096] for i in range(0, len(header), 4096))
    size = struct.pack('<IB', len(stored), compressed)
    mark = b'Inno Setup Setup Data (5.5.0) (u)'
    return program(2048, more=mark + b'\0 the loader has the same words') + mark.ljust(64, b'\0') + struct.pack('<I', zlib.crc32(size)) + size + stored + b'\0' * 32


def nsis(terms, how='lzma', solid=True, wide=False):
    """An NSIS installer as far as its header: the texts of its pages, that of the licence with a 1 (or 2 for RTF) before it."""
    words = ('Name\0', '\x02' if terms.startswith('{\\rtf') else '\x01', terms, '\0Caption\0')
    header = b'\0' * 300 + ''.join(words).encode('utf-16-le' if wide else 'cp1252')
    data = struct.pack('<I', len(header)) * solid + header
    if how == 'lzma':
        spec = {'id': lzma.FILTER_LZMA1, 'dict_size': 1 << 23, 'lc': 3, 'lp': 0, 'pb': 2}
        data = b'\x5d' + struct.pack('<I', 1 << 23) + lzma.compress(data, format=lzma.FORMAT_RAW, filters=[spec])
    elif how == 'deflate':
        packer = zlib.compressobj(9, zlib.DEFLATED, -15)
        data = packer.compress(data) + packer.flush()
    if not solid:
        data = struct.pack('<I', len(data) | 0x80000000) + data
    first = struct.pack('<II', 0, 0xdeadbeef) + b'NullsoftInst' + struct.pack('<II', len(header), len(data) + 28)
    return program(1536) + first + data + b'\0' * 64


def setup_factory():
    return program(4096, more=bytes(b for n in range(0xe0, 0xe8) for b in (n, n)))


def disc():
    return b'\0' * 0x8001 + b'CD001' + b'\0' * 2048


def freearc(encrypted=True):
    return b'ArC\x01' + b'\0' * 60 + (b'tor:7:256mb+aes-256/ctr:n1000:r0:s00:c00:i00' if encrypted else b'lzma:16mb') + b'\0' * 20


# -- MSI --

def _stream_name(name):
    letters = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz._'
    out, name = ('\u4840', name[1:]) if name[0] == '!' else ('', name)
    while name:
        pair, name = name[:2], name[2:]
        values = [letters.index(c) for c in pair]
        out += chr(0x3800 + values[0] + (values[1] << 6)) if len(pair) == 2 else chr(0x4800 + values[0])
    return out


def compound(streams, packed=True):
    """An OLE compound file with 512-byte sectors: small streams in the small stream, the others in sectors of their own.
    `packed`: with the names as Windows Installer writes them; other programs write them plainly."""
    sectors, following = [], []

    def put(data):
        if not data:
            return 0xfffffffe
        first = len(sectors)
        for i in range(0, len(data), 512):
            sectors.append(data[i:i + 512].ljust(512, b'\0'))
            following.append(len(sectors))
        following[-1] = 0xfffffffe
        return first

    small, small_next, entries = b'', [], []
    for name, data in streams.items():
        if len(data) >= 4096:
            start = put(data)
        else:
            start = len(small_next) if data else 0xfffffffe
            for i in range(0, len(data), 64):
                small += data[i:i + 64].ljust(64, b'\0')
                small_next.append(len(small_next) + 1)
            if data:
                small_next[-1] = 0xfffffffe
        entries.append((_stream_name(name) if packed else name, 2, start, len(data)))
    entries.insert(0, ('Root Entry', 5, put(small), len(small)))
    directory = b''
    for i, (name, kind, start, size) in enumerate(entries):
        raw = name.encode('utf-16-le') + b'\0\0'
        right = i + 1 if 0 < i < len(entries) - 1 else 0xffffffff
        directory += raw.ljust(64, b'\0') + struct.pack('<HBBIII', len(raw), kind, 1, 0xffffffff, right, 1 if i == 0 and len(entries) > 1 else 0xffffffff)
        directory += b'\0' * 36 + struct.pack('<IQ', start, size)
    first_directory = put(directory)
    first_small = put(struct.pack(f'<{len(small_next)}I', *small_next).ljust((len(small_next) * 4 + 511) // 512 * 512, b'\xff'))
    tables = 1
    while (len(sectors) + tables) * 4 > tables * 512:
        tables += 1
    fat = following + [0xfffffffd] * tables
    fat += [0xffffffff] * (tables * 128 - len(fat))
    first_table = len(sectors)
    head = b'\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1' + b'\0' * 16 + struct.pack('<5H', 0x3e, 3, 0xfffe, 9, 6) + b'\0' * 10
    head += struct.pack('<4I', tables, first_directory, 0, 4096) + struct.pack('<4I', first_small, 1 if small_next else 0, 0xfffffffe, 0)
    head += struct.pack('<109I', *(list(range(first_table, first_table + tables)) + [0xffffffff] * (109 - tables)))
    return head + b''.join(sectors) + struct.pack(f'<{len(fat)}I', *fat)


def msi(files, folders, wide=False, cabinets=(), terms=None):
    """`folders` {key: (key above, 'DefaultDir')} and `files` {key: (folder's key, 'FileName')} as a Windows Installer package."""
    texts, reference = [''], 3 if wide else 2

    def ref(words):
        if words not in texts:
            texts.append(words)
        return texts.index(words).to_bytes(reference, 'little')

    layout = {'Directory': [('Directory', 0x2d48), ('Directory_Parent', 0x1d48), ('DefaultDir', 0x0fff)],
              'Component': [('Component', 0x2d48), ('Directory_', 0x0d48)],
              'File': [('File', 0x2d48), ('Component_', 0x0d48), ('FileName', 0x0fff), ('FileSize', 0x0104), ('Sequence', 0x0502)],
              'Media': [('DiskId', 0x2502), ('Cabinet', 0x1dff)],
              **({'Control': [('Dialog_', 0x2d48), ('Control', 0x2d32), ('Type', 0x0d14), ('Text', 0x1900 | 0x400)]} if terms else {})}
    rows = {'Directory': [(k, up, name) for k, (up, name) in folders.items()], 'Component': [('c' + k, folder) for k, (folder, _) in files.items()],
            'File': [(k, 'c' + k, name, 77, n + 1) for n, (k, (_, name)) in enumerate(files.items())],
            'Media': [(n + 1, name) for n, name in enumerate(cabinets)],
            'Control': [('Licence', 'Title', 'Text', 'The licence agreement of this game'), ('Licence', 'Paper', 'ScrollableText', terms)]}

    def number(value, width):
        return (value + (1 << width * 8 - 1) & (1 << width * 8) - 1).to_bytes(width, 'little')

    streams = {}
    for table, columns in layout.items():
        raw = b''
        for i, (_, kind) in enumerate(columns):
            for row in rows[table]:
                raw += ref(row[i]) if kind & 0x800 else number(row[i], kind & 0xff)
        streams['!' + table] = raw
    listed = [(table, n + 1, name, kind) for table, columns in layout.items() for n, (name, kind) in enumerate(columns)]
    streams['!_Columns'] = (b''.join(ref(t) for t, _, _, _ in listed) + b''.join(number(n, 2) for _, n, _, _ in listed)
                            + b''.join(ref(name) for _, _, name, _ in listed) + b''.join(number(kind, 2) for _, _, _, kind in listed))
    data = [t.encode('cp1252') for t in texts[1:]]
    streams['!_StringPool'] = struct.pack('<HH', 1252, 0x8000 if wide else 0) + b''.join(struct.pack('<HH', len(t), 1) for t in data)
    streams['!_StringData'] = b''.join(data)
    streams['Binary.large'] = b'large' * 2000
    return compound(streams)


# -- Stand-ins for the tools --

TOOL = '''#!%s -IB
import base64, json, os, re, sys, time
tool, args = os.path.basename(sys.argv[0]), sys.argv[1:]
with open(os.path.join(os.path.dirname(os.path.abspath(sys.argv[0])), 'packages.json')) as f:
    packages = json.load(f)
with open(os.path.join(os.environ['TMPDIR'], 'calls'), 'a') as f:
    f.write(json.dumps([tool, *args]) + '\\n')
def after(flag):
    return args[args.index(flag) + 1] if flag in args else None
def glued(flag):
    return next((a[len(flag):] for a in args if a.startswith(flag)), None)
if tool == 'farc':
    archive, listing, out, password = args[-1], 'list' in args, after('-o'), None
elif tool in ('7z', 'go-unarc'):
    archive, listing = args[-1], args[0] == 'l'
    out = glued('-o') if tool == '7z' else glued('-dp')
    password = glued('-p') if tool == '7z' else os.environ.get('UNARC_PASSWORD')
elif tool in ('unar', 'lsar'):
    archive, listing, out, password = args[-1], tool == 'lsar', after('-o'), after('-p')
elif tool == 'innoextract':
    archive, listing, out = args[-1], '--list' in args, after('-d')
    password = sys.stdin.readline().rstrip('\\n') if after('--password-file') == '-' else None
elif tool == 'unshield':
    archive, listing, out, password = args[-1], args[0] == 'l', after('-d'), None
else:
    archive, listing, out, password = args[0], False, after('-o'), None
what = packages[os.path.basename(archive)]
if what['tool'] != tool.replace('lsar', 'unar'):
    sys.exit('the wrong tool was used: ' + tool)
if what.get('hang') == ('list' if listing else 'unpack'):
    time.sleep(60)
if what.get('codec'):
    if not listing:
        print("error: unsupported or unavailable codec: '" + what['codec'] + "'", file=sys.stderr)
        sys.exit(1)
wrong = bool(what.get('password')) and password != what['password']
files = {name: base64.b64decode(data) for name, data in what['files'].items()}
if what.get('strange') and (what['strange'] == 'changed' or '--no-extract-unknown' in args):
    print('Unexpected setup loader magic' if what['strange'] == 'changed' else 'Unexpected setup data version: 5.2.4')
    sys.exit(2)
if what.get('warns'):
    print(what['warns'], file=sys.stderr)
if listing:
    if tool == 'innoextract':
        for name, data in files.items():
            print(what.get('says', len(data)), name)
    elif tool == '7z':
        for name, data in files.items():
            print('Path = %%s\\nSize = %%d\\nAttributes = A -rw-r--r--\\nEncrypted = %%s\\n' %% (name, what.get('says', len(data)), '+' if what.get('password') else '-'))
    elif tool == 'farc':
        print(json.dumps({'schema_version': 1, 'total_files': len(files), 'entries': [{'path': n, 'size': len(d), 'is_dir': False} for n, d in files.items()]}))
    elif tool == 'lsar':
        print(json.dumps({'lsarContents': [{'XADFileName': n, 'XADFileSize': len(d), 'XADIsEncrypted': bool(what.get('password'))} for n, d in files.items()]}))
    else:
        for name, data in files.items():
            print('2011-03-13 07:06:40 %%11d%%s%%s' %% (len(data), '*' if what.get('password') else ' ', name))
    sys.exit(0)
if wrong and tool == 'innoextract':     # the real one ends as if all were well
    sys.exit(password and 'Incorrect password provided')
if wrong:
    print({'unar': 'Failed! (Missing or wrong password)'}.get(tool, 'ERROR: wrong password') + ' ' + str(password))
    sys.exit(2)
if tool == 'unshield' and after('-g'):
    group = re.sub(r'[<>\\[\\] ]', '_', after('-g'))
    files = {name: data for name, data in files.items() if name.split('/')[0] == group}
for name in what.get('lacks', ()):
    del files[name]
if what.get('swells'):
    held = b'x' * (what['swells'] << 20)
    time.sleep(what.get('for', 20))
for name, data in files.items():
    path = os.path.join(out, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, 'wb') as f:
        f.write(data)
if what.get('link'):
    os.symlink('/etc/hosts', os.path.join(out, 'link'))
if what.get('escape'):
    with open(what['escape'], 'w') as f:
        f.write('out')
if what.get('tries'):    # each in turn, and what came of it
    import socket, subprocess
    came = {}
    for name, (kind, where) in what['tries'].items():
        try:
            if kind == 'read':
                open(where, 'rb').read(1)
            elif kind == 'list':
                os.listdir(where)
            elif kind == 'write':
                open(where, 'w').close()
            elif kind == 'connect':
                socket.create_connection(('127.0.0.1', where), 5).close()
            elif kind == 'start':
                subprocess.run(where, check=True, stdout=subprocess.DEVNULL)
            elif kind == 'become':
                os.execv(where[0], where)
            elif kind == 'service':     # how a program reaches the Finder, other programs and the clipboard
                import ctypes
                system, port = ctypes.CDLL(None), ctypes.c_uint()
                if system.bootstrap_look_up(ctypes.c_uint.in_dll(system, 'bootstrap_port'), where.encode(), ctypes.byref(port)):
                    raise PermissionError
            came[name] = 'done'
        except Exception as error:
            came[name] = type(error).__name__
    with open(os.path.join(out, 'came.json'), 'w') as f:
        json.dump(came, f)
if what.get('floods'):
    with open(os.path.join(out, 'flood'), 'wb') as f:
        for _ in range(100):
            f.write(b'x' * 100000)
            f.flush()
            time.sleep(.05)
''' % sys.executable


def stand_ins(folder, packages, tools=('7z', 'unar', 'lsar', 'innoextract', 'sfextract', 'go-unarc', 'farc', 'unshield')):
    """Tools in `folder` that know `packages`: {archive's name: {'tool', 'files': {name: bytes}, 'password', ...}}."""
    os.makedirs(folder, exist_ok=True)
    known = {name: dict(what, files={n: base64.b64encode(d).decode() for n, d in what['files'].items()}) for name, what in packages.items()}
    with open(os.path.join(folder, 'packages.json'), 'w') as f:
        json.dump(known, f)
    for tool in tools:
        path = os.path.join(folder, tool)
        with open(path, 'w') as f:
            f.write(TOOL)
        os.chmod(path, 0o755)
    return folder
