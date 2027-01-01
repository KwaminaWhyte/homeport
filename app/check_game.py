"""Says what a player's copy of a game is and what stands between it and a Mac app. Reads files, never runs them and
never unpacks them. Used by make_game.py check.

    examine(place, work, survey, listed) -> {"name", "kind", "verdict", "title", "advice", "game", "programs",
                                             "layers", "steps", "tools"}

verdict: listed   on Homeport's list, ready to add      version  a listed game, but another version of it
         maybe    nothing it asks for is known to lack  work     needs things Homeport does not have yet
         unpack   an archive or installer around it     never    protection or anti-cheat that cannot be converted
         nothing  no Windows program in there

Repack files are recognised by their bytes and names only: nothing in a repack is executed, and a wrapper, decoy,
Defender tool, setup program or script is never offered as the game."""
import os, re, zipfile
import other_machines
import peel_formats as formats, rpg_maker

MOST_FILES, LARGEST = 100000, 512 << 20
FIRST_READ, HEAD_SCAN, TAIL_SCAN, MAX_LOOK = 64 << 10, 3 << 20, 65536, 400
# Programs that come with a game and are not it.
HELPERS = (r'unins.*|uninst.*|.*redist.*|dx(web)?setup.*|directx.*|dotnet.*|oalinst.*|physx.*|crash.*|.*crash[-_ ]?(handler|pad|report|send|dump).*|.*report(er)?\d*|.*updat.*|.*patch.*|'
           r'.*regfix.*|activat.*|.*prereq.*|.*subprocess.*|luac?(jit)?[\d.]*|pythonw?[\d.]*|'
           r'touchup.*|cleanup.*|.*[-_ ]debug|.*helper.*|.*server.*|.*editor.*|vc_?.*x(86|64).*|pbsvc.*|punkbuster.*|gamespy.*|register.*|config.*|.*launcher.*|autorun.*')
SETUP = r'(setup|install).*|.*(setup|installer)'
ISO_WORDS = (b'CD001', b'CD002', b'BEA01', b'NSR02', b'NSR03')
SETUP_FACTORY_MARK = bytes(b for n in range(0xe0, 0xe8) for b in (n, n))  # before the files it carries
SCRIPT_EXT = ('.vbs', '.vbe', '.js', '.jse', '.wsf', '.cmd', '.bat', '.ps1')
DECOY = re.compile(r'(?i)(?:disable|turn[\s_-]*off|stop|block|bypass|kill|remove|switch[\s_-]*off).{0,24}(?:defender|antivirus|anti-virus|security|firewall)'
                   r'|windows[\s_-]*defender|defender[\s_-]*(?:control|off|killer|remover|disabler|switch)'
                   r'|(?:^|[^a-z])(?:decoy|keygen|crack(?:ed)?|trainer|cheat|hacker?)(?:[^a-z]|$)')
UNPACKER = re.compile(r'(?i)^(?:wrar|winrar|unrar|7z)[-_.\d]*(?:x64|x86)?[-_.\d]*\.exe$')
REDIST = re.compile(r'(?i)(?:^|/)(?:_?commonredist|_?redist(?:ributables?)?|prerequisites?|directx)/')
STEP = re.compile(r'(?i)^step\s*\d+\s*[-.):]')
STEP_EXT = ('', '.exe', '.com', '.msi', '.rar', '.zip', '.7z', '.bin', '.iso', '.dat', '.catalyst')
UNREAL = re.compile(r'(?i)(?:^|/)(?<!engine/)binaries/(?:win(?:32|64)|wingdk)/[^/]+$')     # the game itself; the program at the top only starts it
TAMPERS = re.compile(rb'(?i)DisableRealtimeMonitoring|[SA][ed][td]-MpPreference|DisableAntiSpyware|\bWinDefend\b|netsh\s+(?:advfirewall|firewall)\b[^\r\n]*\b(?:off|disable)\b')
LHA = re.compile(rb'(?s)..-(?:lh[0-7dx]|lz[45s]|pm[0-2])-')
NSIS = re.compile(rb'Nullsoft(?:Inst|\.NSIS| Install)')     # and not Nullsoft's video format, which players know

# key -> (kind, words, tool, how). Tools are free programs that unpack each layer without running it.
FORMATS = {
    'rar5': ('archive', 'a RAR5 archive', 'unar/lsar', 'lsar lists it and unar unpacks it'),
    'rar4': ('archive', 'a RAR archive', 'unar/lsar', 'lsar lists it and unar unpacks it'),
    'lha': ('archive', 'an LHA archive', 'unar/lsar', 'lsar lists it and unar unpacks it, with its Japanese names'),
    '7z': ('archive', 'a 7-Zip archive', '7z', '7z x <file> -o<folder>'),
    '7zsfx': ('installer', 'a 7-Zip self-extracting archive', '7z', '7z x <file> -o<folder> instead of running it'),
    'rarsfx': ('installer', 'a RAR self-extracting archive', 'unar/lsar', 'lsar lists it and unar unpacks it instead of running it'),
    'cab': ('archive', 'a Windows cabinet', '7z', '7z x <file> -o<folder>'),
    'installshield_cab': ('installer', 'an InstallShield cabinet', 'unshield', 'unshield x <file>'),
    'installshield': ('installer', 'an InstallShield installer', 'unar/lsar', 'unar <file>'),
    'msi': ('installer', 'a Windows Installer package (MSI)', 'msiextract', 'msiextract <file> extracts without installing; 7z x also works'),
    'inno': ('installer', 'an Inno Setup installer', 'innoextract', 'innoextract -d <folder> <file>'),
    'nsis': ('installer', 'an NSIS installer', '7z', '7z x <file> -o<folder>'),
    'setupfactory': ('installer', 'a Setup Factory installer', 'sfextract', 'sfextract <file> -o <folder>'),
    'innonew': ('installer', 'an Inno Setup installer of a new kind', 'innoextract', 'innoextract -d <folder> <file>, with a version after 1.9: Homeport brings one'),
    'clickteam': ('installer', 'a Clickteam installer', '', 'no free tool that Homeport has opens it: install it on a Windows PC'),
    'vise': ('installer', 'an Installer VISE installer', '', 'no free tool that Homeport has opens it: install it on a Windows PC'),
    'installshield3': ('installer', 'an archive of InstallShield 3 or older', '', 'no free tool that Homeport has opens it: install it on a Windows PC'),
    'advinst': ('installer', 'an Advanced Installer package (ADVINSTSFX)', '7z', '7z x <file> -o<folder>, then msiextract the .msi'),
    'iso': ('disc', 'a disc image', '7z', '7z x <file> -o<folder>, or unar, or open it with Finder'),
    'freearc': ('packed', 'a FreeArc archive', 'go-unarc', 'go-unarc unpacks it'),
    'freearc_fitgirl': ('packed', "a FreeArc archive with FitGirl's checksum", 'farc', 'farc detects FitGirl CRC-32 and unpacks it, with its fogg decoder beside it'),
    'storezip': ('archive', 'a store-only outer ZIP wrapper', 'unar/lsar', 'unar <file> unpacks the outer .zip without running anything'),
    'defender': ('decoy', 'a tool that switches off Defender, not the game', '', 'Do not run it.'),
    'decoy': ('decoy', 'a decoy or protection-switching tool, not the game', '', 'Do not run it.'),
    'setup': ('installer', 'a setup program or wrapper', '', 'Do not run it unless its format is known and a free extractor opens it.'),
    'step': ('decoy', 'a step in a repack installer, not the game', '', 'Do not run it.'),
    'script': ('decoy', 'a script, not the game', '', 'Do not run it.'),
}
EXTRA_TOOLS = {'advinst': ('msiextract',)}
CLOSED = ('clickteam', 'vise', 'installshield3')     # known, and nothing here opens them
INNO_NEW = re.compile(rb'(?s)rDlPtS.{6}\x02\0\0\0')     # how the start of Inno Setup 6.5 and later finds the rest
COMPOUND = b'\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1'
INSTALLERS = [bytes([n, 0x10, 0x0c, 0, 0, 0, 0, 0, 0xc0, 0, 0, 0, 0, 0, 0, 0x46]) for n in (0x82, 0x84, 0x86)]  # transform, package, patch
FALLBACK_EXT = {'.lzh': 'lha', '.lha': 'lha', '.rar': 'rar4', '.7z': '7z', '.iso': 'iso', '.msi': 'msi', '.cab': 'cab', '.catalyst': 'freearc'}
OPEN = {'archive': 'Open it with The Unarchiver or Keka, which are free, then check the folder that comes out.',
        'disc': 'Double-click it in Finder to open the disc, then check what is on it.',
        'packed': 'Homeport opens this kind of archive with the free unpackers it brings: go-unarc, and farc with its fogg decoder for FitGirl archives.',
        'installer': 'Install the game on a Windows PC, then copy its folder here and check that.'}


def directory_of(head):
    """Where a compound file, which Microsoft used for many kinds of document, lists its parts; None for other files."""
    if not head.startswith(COMPOUND) or len(head) < 52:
        return None
    return (int.from_bytes(head[48:52], 'little') + 1) << min(int.from_bytes(head[30:32], 'little'), 12)


def holds_installer(head, tail):
    """Whether a compound file is a Windows Installer package, and not Explorer's Thumbs.db or a document: by its root's class, or by
    the way the installer packs the names of its tables. When the list of parts is out of reach, it counts as one."""
    at = directory_of(head)
    parts = tail or (head[at:at + 512] if at else b'')
    if len(parts) < 128:
        return True
    names = b''.join(parts[i:i + 64] for i in range(0, len(parts) - 127, 128))
    return parts[80:96] in INSTALLERS or any(0x38 <= high <= 0x48 for high in names[1::2])


def program_kind(head):
    """'exe', 'dll' or None, by a Windows program's own header."""
    at = int.from_bytes(head[0x3c:0x40], 'little')
    if head[:2] != b'MZ' or head[at:at + 4] != b'PE\0\0' or len(head) < at + 24:
        return None
    return 'dll' if int.from_bytes(head[at + 22:at + 24], 'little') & 0x2000 else 'exe'


def own_parts(head):
    """(where a program's resources start, where its last part ends), by its table of parts; (0, 0) when that cannot be read.
    An installer carries its archive behind these; an archive's first bytes before them are only what the program looks for."""
    at = int.from_bytes(head[0x3c:0x40], 'little')
    if not program_kind(head):
        return 0, 0
    first, end = at + 24 + int.from_bytes(head[at + 20:at + 22], 'little'), 0
    resources = None
    for n in range(int.from_bytes(head[at + 6:at + 8], 'little')):
        part = head[first + 40 * n:first + 40 * n + 40]
        size, start = int.from_bytes(part[16:20], 'little'), int.from_bytes(part[20:24], 'little')
        if len(part) == 40 and size:
            end = max(end, start + size)
            resources = start if part.startswith(b'.rsrc') else resources
    return (end if resources is None else resources), end


def magic_of(head, tail=b''):
    """Format key from a file's first bytes (and last for installers), or None."""
    if len(head) >= 0x8006 and head[0x8001:0x8006] in ISO_WORDS:
        return 'iso'
    if head.startswith(COMPOUND):
        return 'msi' if holds_installer(head, tail) else None
    if head.startswith(b'Rar!\x1a\x07\x01\x00'):
        return 'rar5'
    if head.startswith(b'Rar!\x1a\x07'):
        return 'rar4'
    if head.startswith(b'7z\xbc\xaf\x27\x1c'):
        return '7z'
    if head.startswith(b'ArC\x01'):
        return 'freearc_fitgirl' if formats.freearc_poly(tail) == 'fitgirl' else 'freearc'
    if head.startswith(b'MSCF'):
        return 'cab'
    if head.startswith(b'\x13\x5d\x65\x8c'):
        return 'installshield3'
    if head.startswith(b'ISc('):
        return 'installshield_cab'
    if LHA.match(head):
        return 'lha'
    if head[:2] == b'MZ':
        if program_kind(head) == 'dll':     # a part of a program: an installer is one itself
            return None
        blob = head + tail
        carried, end = own_parts(head)
        if end and head[end:end + 5] == b'wwgT)':
            return 'clickteam'
        if end and head[end:end + 4] == b'ESIV':
            return 'vise'
        if b'ADVINSTSFX' in blob:
            return 'advinst'
        if b'Inno Setup' in blob or b'JR.Inno.Setup' in blob:
            return 'innonew' if INNO_NEW.search(blob) else 'inno'
        if b'Setup Factory' in blob or b'Indigo Rose' in blob or b'IRSetup' in blob or SETUP_FACTORY_MARK in blob:
            return 'setupfactory'
        if NSIS.search(blob):
            return 'nsis'
        if b'7-Zip SFX' in blob or b'7z\xbc\xaf\x27\x1c' in blob[carried:]:
            return '7zsfx'
        if b'WinRAR SFX' in blob or b'Rar!\x1a\x07' in blob[carried:]:
            return 'rarsfx'
        if b'InstallShield' in blob:
            return 'installshield'
    return None


def probe_file(path):
    """First 64 KiB, the rest of the first 3 MiB for PE files, and the last 64 KiB when needed. Never runs it."""
    try:
        size = os.path.getsize(path)
        with open(path, 'rb') as f:
            head = f.read(min(size, FIRST_READ))
            tail = b''
            if head[:2] == b'MZ':
                if size > len(head):
                    head += f.read(min(size - len(head), HEAD_SCAN - len(head)))
                if size > len(head):
                    f.seek(max(size - TAIL_SCAN, 0))
                    tail = f.read()
            elif head.startswith(b'ArC\x01'):
                if size > 4096:
                    f.seek(size - 4096)
                    tail = f.read(4096)
                else:
                    tail = head
            elif (at := directory_of(head)) and at + 512 > len(head):
                f.seek(at)
                tail = f.read(512)
        return head, tail
    except OSError:
        return b'', b''


def zip_probe(z, info):
    """A member's first bytes (and last for stored files), reading only a bounded part of the entry."""
    try:
        with z.open(info) as f:
            head = f.read(min(info.file_size, FIRST_READ))
            tail = b''
            if head[:2] == b'MZ' and info.file_size > len(head):
                head += f.read(min(info.file_size - len(head), HEAD_SCAN - len(head)))
                if info.file_size > len(head) and info.compress_type == zipfile.ZIP_STORED:
                    f.seek(max(info.file_size - TAIL_SCAN, 0))
                    tail = f.read()
            elif (at := directory_of(head)) and len(head) < at + 512 <= HEAD_SCAN:
                f.seek(at)
                tail = f.read(512)
        return head, tail
    except (OSError, EOFError, RuntimeError, NotImplementedError, zipfile.BadZipFile):
        return b'', b''


def kind_of(path):
    """What a file is by its first bytes: (kind, words), or None for everything else."""
    head, tail = probe_file(path)
    key = magic_of(head, tail)
    if not key:
        return None
    kind, words = FORMATS[key][:2]
    return kind, words


def is_step(name):
    """A numbered step of a repack, and not a sound called Step1.ogg."""
    base = os.path.basename(name)
    return bool(STEP.match(base)) and os.path.splitext(base)[1].lower() in STEP_EXT + SCRIPT_EXT


def looks_script(name, head):
    """A script, including one renamed to look like something else."""
    if os.path.splitext(name.lower())[1] in SCRIPT_EXT:
        return True
    if head[:2] == b'MZ':
        return False
    probe = head[:4096].lower()
    return any(mark in probe for mark in (b'wscript.', b'createobject(', b'on error resume next'))


def wrapper_reason(name):
    """'defender'/'decoy'/'step'/'setup' when the name says this is not the game, else None."""
    base = os.path.basename(name)
    low = base.lower()
    if os.path.splitext(low)[1] not in ('.exe', '.com', '.scr', '.bat', '.cmd', '.vbs', '.vbe', '.js', '.jse', '.wsf', '.ps1'):
        return None
    stem = os.path.splitext(low)[0]
    if DECOY.search(low) or stem in ('defender', 'defendercontrol', 'defender_control'):
        return 'defender' if 'defender' in low else 'decoy'
    if is_step(base):
        return 'step'
    if re.fullmatch(SETUP, stem) or re.fullmatch(r'.*(setup|installer).*', stem):
        return 'setup'
    return None


def _layer(name, key):
    kind, words, tool, how = FORMATS[key]
    return {'name': name, 'key': key, 'kind': kind, 'format': words, 'tool': tool, 'how': how}


def classify(name, head, tail=b''):
    """The layers one file shows: by its bytes first, then by a name that marks a repack tool or decoy."""
    out, key = [], magic_of(head, tail)
    if looks_script(name, head) and not is_readme(name):
        out.append(_layer(name, 'defender' if TAMPERS.search(head.replace(b'\0', b'')) else 'script'))
    elif key:
        out.append(_layer(name, key))
    reason = wrapper_reason(name)
    if reason in ('defender', 'decoy') and not any(item['key'] == reason for item in out):
        out.append(_layer(name, reason))
    elif reason == 'step' and not out:
        out.append(_layer(name, 'step'))
    elif reason == 'setup' and not out:
        out.append(_layer(name, 'setup'))
    return out


def is_readme(name):
    """Password.txt, readme.txt, readme.nfo and the like."""
    base = os.path.basename(name).lower()
    stem, ext = os.path.splitext(base)
    if ext not in ('.txt', '.nfo', '.md', '.html', '.htm', ''):
        return False
    return (stem in ('readme', 'read me', 'password', 'pass', 'passwords', 'readme first')
            or stem.startswith(('readme', 'password', 'read-me', 'read_me', 'passwords'))
            or stem.startswith(('\u5bc6\u7801', '\u5b89\u88c5\u8bf4\u660e')))


def password_hint(name, data):
    """A short printable line about a password from Password.txt or a readme, or ''."""
    text = data[:4096].decode('utf-8', 'replace')
    lines = [re.sub(r'\s+', ' ', ''.join(ch for ch in line if ch.isprintable()).strip()) for line in text.splitlines()]
    lines = [line for line in lines if line]
    for line in lines:
        if re.search(r'(?i)password|pass\s*[:=]|\u5bc6\u7801', line):
            return line[:160]
    if os.path.basename(name).lower().startswith(('password', 'pass')):
        for line in lines:
            if len(line) <= 120 and not re.search(r'(?i)http|www\.|ocean|games', line):
                return line
    return ''


def step_for(entry):
    """One layer's place in the step-by-step guidance."""
    name, key = os.path.basename(entry['name']), entry['key']
    if key == 'storezip':
        return 'Unpack the outer .zip with unar or 7z: it only stores the files as a wrapper, then look at what comes out.'
    if key in ('rar4', 'rar5', 'lha'):
        return f'Use lsar to list {name}, then unar to unpack it (free tool: unar/lsar). If it asks for a password, read Password.txt or the readme.'
    if key == '7z':
        return f'Unpack {name} with 7z x "{name}" -o<folder> (free tool: 7z).'
    if key == '7zsfx':
        return f'Open {name} with 7z instead of running it: 7z x "{name}" -o<folder> (free tool: 7z).'
    if key == 'rarsfx':
        return f'Open {name} with lsar and unar instead of running it (free tool: unar/lsar).'
    if key == 'advinst':
        return f'Unpack {name} with 7z x "{name}" -o<folder> to find the MSI, then extract that with msiextract (free tools: 7z, msiextract). Do not run the exe.'
    if key == 'msi':
        return f'Extract {name} with msiextract, or 7z x, without installing it (free tool: msiextract). It works even if the file was renamed.'
    if key == 'inno':
        return f'Unpack {name} with innoextract -d <folder> "{name}" (free tool: innoextract). Do not run the installer; if it asks for a password, read Password.txt or the readme.'
    if key == 'innonew':
        return f'Unpack {name} with innoextract -d <folder> "{name}" (free tool: innoextract, a version after 1.9; Homeport brings one). Do not run the installer.'
    if key == 'setupfactory':
        return f'Unpack {name} with sfextract (free tool: sfextract). Do not run the installer.'
    if key in CLOSED:
        return f'Install {name} on a Windows PC and bring the folder it makes: Homeport has no free tool that opens {FORMATS[key][1]}.'
    if key == 'nsis':
        return f'Unpack {name} with 7z x "{name}" -o<folder> (free tool: 7z). Do not run the installer.'
    if key == 'cab':
        return f'Unpack {name} with 7z x "{name}" -o<folder> (free tool: 7z).'
    if key == 'installshield_cab':
        return f'Unpack {name} with unshield x "{name}" (free tool: unshield), with the other data files beside it. Do not run the installer.'
    if key == 'installshield':
        return f'Open {name} with unar (free tool: unar/lsar) instead of running it.'
    if key == 'iso':
        return f'Extract the disc image {name} with 7z x or unar, or open it with Finder, then check what is on it (free tool: 7z or unar/lsar).'
    if key == 'freearc':
        return f'Unpack {name} with go-unarc (free tool: go-unarc); it is a FreeArc archive. Use the password from Password.txt or the readme if it asks.'
    if key == 'freearc_fitgirl':
        return f'{name} uses FitGirl\'s modified FreeArc checksum and its fogg audio codec. Homeport unpacks it with the free tool farc and the fogg decoder beside it; do not run the setup program.'
    if key == 'script':
        return f'Do not run {name}; it is a script, not the game. Delete it if you do not trust it.'
    if key in ('defender', 'decoy'):
        return f'Do not run {name}; it is a decoy or a tool that switches off protection, not the game.'
    if key == 'setup':
        return f'Do not run {name}; it is a setup program or wrapper, not the game. Open it with the free extractor for its format if you know it.'
    if key == 'step':
        return f'Do not run {name}; it is a step in a repack installer, not the game.'
    return f'Do not run {name}.'


def grouped(layers):
    """The layers to open, those of one format together: a repack may have twenty of the same."""
    out = {}
    for entry in layers:
        out.setdefault(entry['key'], []).append(entry)
    return out.items()


def aside(name):
    """Whether a package or program is a tool that comes along, and does not lead to the game."""
    base = os.path.basename(name)
    return bool(DECOY.search(base) or UNPACKER.match(base) or re.fullmatch(HELPERS, os.path.splitext(base)[0].lower()) or REDIST.search(name))


def add_plan(result, layers, hints=()):
    """Fill layers, steps, tools and the guidance advice from the layers found. The steps name only what leads to the game:
    what a package brings to switch off protection, or to install Microsoft's libraries, is only warned about."""
    steps, tools, leave, seen, kept = [], [], [], set(), []
    # In numbered steps the last archive holds the game: those before it prepare Windows for it.
    numbered = {e['name']: int(m[1]) for e in layers if FORMATS[e['key']][0] == 'archive' and (m := re.match(r'(?i)step\s*(\d+)', os.path.basename(e['name'])))}
    last = max(numbered.values(), default=0)
    for entry in layers:
        mark = (entry['name'], entry['key'])
        if mark in seen:
            continue
        seen.add(mark)
        base = os.path.basename(entry['name'])
        if FORMATS[entry['key']][0] == 'decoy' or aside(entry['name']) or numbered.get(entry['name'], last) < last:
            leave.append(base)
        else:
            kept.append(entry)
    result['layers'] = [{k: e[k] for k in ('name', 'format', 'tool', 'how')} for e in kept] or \
                       [{k: e[k] for k in ('name', 'format', 'tool', 'how')} for e in layers]
    for key, entries in grouped(kept):
        step = step_for(entries[0])
        if len(entries) > 1:
            step += f' The same goes for {len(entries) - 1} more like it.'
        steps.append(step)
        for tool in (entries[0]['tool'], *EXTRA_TOOLS.get(key, ())):
            if tool and tool not in tools:
                tools.append(tool)
    if leave:
        names = leave[:3] + ([f'{len(leave) - 3} more'] if len(leave) > 3 else [])
        steps.append(f'Do not run or open {in_words(names)}: {"it is" if len(leave) == 1 else "they are"} not part of the game.')
    if hints:
        steps.append(f'The password is in {os.path.basename(hints[0][0])}.')
    result['steps'] = steps
    result['tools'] = tools
    if tools:
        result['advice'].append('Free tools that unpack it without running anything: ' + ', '.join(tools) + '.')
    elif steps and any(FORMATS[e['key']][0] == 'decoy' or e['key'] == 'setup' for e in layers):
        result['advice'].append('Do not run any of these files.')


def rank(path, size):
    """The game itself first: not a helper, near the top, large."""
    name = os.path.splitext(os.path.basename(path))[0].lower()
    return bool(re.fullmatch(HELPERS, name)), bool(re.fullmatch(SETUP, name)), -1 if UNREAL.search(path) else path.count('/'), -size


def in_order(files):
    """[(path, size)] by rank. A small program that starts a much larger one of its own name in a folder below comes after that one."""
    files = sorted(files, key=lambda f: (rank(*f), f[0]))
    word = lambda path: re.sub(r'[\W_]', '', os.path.splitext(os.path.basename(path))[0].lower())
    if files:
        first, size = files[0]
        for i, (path, large) in enumerate(files[1:], 1):
            if not any(rank(path, large)[:2]) and path.count('/') > first.count('/') and large >= 4 * size and min(len(word(first)), len(word(path))) > 2 \
                    and (word(path).startswith(word(first)) or word(first).startswith(word(path))):
                return [files[i], *files[:i], *files[i + 1:]]
    return files


def listing(place):
    """Every file as (path inside, size). Nothing is opened."""
    if zipfile.is_zipfile(place) and not place.lower().endswith('.exe'):
        with zipfile.ZipFile(place) as z:
            return [(i.filename, i.file_size) for i in z.infolist()[:MOST_FILES] if not i.is_dir()]
    if os.path.isfile(place):
        return [(os.path.basename(place), os.path.getsize(place))]
    out = []
    for folder, folders, names in os.walk(place):
        folders.sort()
        for name in sorted(names):
            path = os.path.join(folder, name)
            if not os.path.islink(path):
                out.append((os.path.relpath(path, place), os.path.getsize(path)))
        if len(out) > MOST_FILES:
            break
    return out[:MOST_FILES]


def from_zip(place, files, wanted, work):
    """The wanted programs, with empty stand-ins for the files beside them: what lies beside a program says a lot about it."""
    root = os.path.join(work, 'look')
    with zipfile.ZipFile(place) as z:
        for name, size in files:
            target = os.path.realpath(os.path.join(root, name))
            if not target.startswith(os.path.realpath(root) + os.sep):
                continue
            os.makedirs(os.path.dirname(target), exist_ok=True)
            with open(target, 'wb') as out:
                if name in wanted:
                    with z.open(name) as source:
                        for part in iter(lambda: source.read(1 << 20), b''):
                            out.write(part)
    return root


def program(path, inside, size, survey, files=()):
    found = survey(path)
    here = {os.path.basename(name).lower(): name for name, _ in files}
    for f in [f for f in found if f.get('lost')]:   # a library elsewhere in this copy is not lost
        names = f['what'].split(', ')
        if places := [here[n] for n in names if n in here]:
            f['what'] = ', '.join(n for n in names if n not in here)
            found.insert(found.index(f), {'kind': 'library', 'what': ', '.join(n for n in names if n in here), 'state': 'partly',
                                          'more': f'elsewhere in this copy: {", ".join(places)}; it has to go beside the program'})
    found = [f for f in found if f['what']]
    machine = next((f['what'] for f in found if f['kind'] == 'processor'), '')
    return {'name': os.path.basename(inside), 'path': inside, 'size': size, 'machine': machine,
            'engine': next((f['what'] for f in found if f['kind'] == 'engine'), ''), 'found': found}


def starts(first, other):
    """Whether the first program only starts the other: it can, it neither draws nor plays anything itself, and the other is far larger and below it."""
    itself = any(f['kind'] in ('sound', 'input', 'video', 'library', 'code') or f['kind'] == 'graphics' and f['what'] != 'GDI' for f in first['found'])
    return any(f['what'] == 'starts other programs' for f in first['found']) and not itself \
        and other['size'] >= 4 * first['size'] and other['path'].count('/') > first['path'].count('/')


def in_words(names):
    return names[0] if len(names) == 1 else ', '.join(names[:-1]) + ' and ' + names[-1]


def judge(found):
    """verdict, title, advice of one program."""
    never = [f['what'] for f in found if f['state'] == 'never']
    machine = next((f for f in found if f['kind'] == 'processor'), None)
    missing = [f for f in found if f['state'] == 'missing' and f['kind'] not in ('package', 'processor')]
    wide = bool(machine) and machine['what'] == '64-bit x86'
    if never:
        return 'never', 'This copy is locked', [f'It is protected by {" and ".join(never)}, which only works on Windows.',
                                                'A copy sold without protection, for example from GOG, may work.']
    if machine and machine['state'] == 'missing':
        what = machine['what']
        if what == 'unread':
            return 'work', 'Homeport could not read this program', [machine['more']]
        advice = {'64': 'It is made for Windows on ARM. The version for other PCs may work: check that one.',
                  '.N': 'It is not made of machine code. Look for a Mac version that uses Mono or .NET.',
                  '16': 'It is for Windows 3.1 or older. Homeport converts games for Windows 95 and later. If this one also came in a newer version, check that one.'}.get(what[:2], 'DOSBox, which is free, runs these on a Mac.' if 'DOS' in what else machine['more'])
        return 'work', f'It is a {what.removesuffix(" program")} program' if what != 'not a Windows program' else 'It is not a Windows program', [advice] if advice else []
    if packed := next((f for f in missing if f['kind'] == 'protection'), None):
        return 'work', 'Its program is packed', ['It is packed or encrypted: it unpacks itself while it runs, and Homeport needs the code before that.' if packed['what'].startswith('code')
                                                 else f'It is packed with {packed["what"]}, and Homeport cannot open that{": " + packed["more"] if packed["more"] else ""}.',
                                                 'Another edition of the game may not be packed.']
    if any(f['what'] == 'Mono' for f in missing):
        return 'work', 'It makes its code while it runs', ['Mono, which it is made with, turns the game\'s own code into machine code while it runs, and Homeport needs that before.',
                                                          'Look for a Mac version of the game.']
    runtimes = [f for f in missing if f['kind'] in RUNTIMES]
    lost = [n for f in missing if f.get('lost') for n in f['what'].split(', ')]
    asked = {n.partition('_')[0].upper() for f in runtimes for n in f['what'].split(', ')}      # D3DX11 is d3dx11_43.dll, which is told already
    missing = [f for f in missing if f['kind'] not in RUNTIMES and not f.get('lost') and f['what'].partition(' ')[0].upper() not in asked]
    bring = []      # what this copy lacks
    bring += [f['more'] for f in runtimes]
    if names := lost:
        one = len(names) == 1
        bring.append(f'The game asks for {in_words(names) if len(names) < 5 else f"{len(names)} libraries of its own"}, and {"it is" if one else "they are"} not beside its program. Check the whole folder of the game.')
    if bring and not missing:
        return 'work', f'It needs {in_words([n for f in runtimes for n in f["what"].split(", ")])}' if runtimes else 'A part of the game is not there', bring
    if missing:
        names, spare = list(dict.fromkeys(f['what'] for f in missing)), sum(f['state'] == 'optional' for f in found)
        count = len(names)
        advice = [f'Homeport cannot do {in_words(names)} yet, and the game needs {"it" if count == 1 else "them"} to run.' if count < 5
                  else f'The game needs {count} things to run that Homeport cannot do yet.']
        if spare:
            advice.append(f'{spare} more {"is" if spare == 1 else "are"} not there either, but the game may do without {"it" if spare == 1 else "them"}.')
        advice += bring
        if wide:
            advice.append('Homeport can do more for 32-bit games. If this one also came in a 32-bit version, check that one.')
        return 'work', f'{count} part{" is" if count == 1 else "s are"} missing', advice + ['Copy the report and open an issue on Homeport\'s GitHub page: it says what to add.']
    calls = next((f['what'] for f in found if f['kind'] == 'calls'), '')
    spare = list(dict.fromkeys(f['what'] for f in found if f['state'] == 'optional'))
    advice = [f'{"It is a 64-bit game, and those are new to Homeport: " if wide else ""}{calls} are not there yet. If the game uses one of them, it stops.'] if calls else []
    if spare:
        advice.append(f'Not there yet{" either" if calls else ""}: {in_words(spare) if len(spare) < 5 else f"{len(spare)} parts, listed below"}. The game may do without {"it" if len(spare) == 1 else "them"}.')
    return 'maybe', 'It looks possible', [*(advice or ['Nothing it asks for is known to be missing.']), 'Homeport makes it into a Mac app and tries it once, out of sight. How far it plays shows when you play it.']


RUNTIMES = ('runtime', 'mono')      # Microsoft's libraries, and the Mono of a Unity game
FOR_PICTURES = ('GDI+', 'D3DX10', 'D3DX11')    # for single pictures: a program may ask for them and draw without. Murk does.


def refusal(found):
    """Why making an app of this program is no use, before anything is built: (what, more, whether a try can help), or None."""
    if any(f['state'] in ('missing', 'never') and f['kind'] in ('processor', 'protection', 'code') and f['what'] != 'unread' for f in found):
        _, title, advice = judge(found)
        return title + '.', ' '.join(advice), False
    if runtime := next((f for f in found if f['kind'] in RUNTIMES and f['state'] == 'missing'), None):
        what, _, more = runtime['more'].partition('. ')
        return what + '.', more, False
    if parts := list(dict.fromkeys(f['what'] for f in found if f['state'] == 'missing' and f['kind'] == 'graphics' and f['what'] not in FOR_PICTURES)):
        it = 'it' if len(parts) == 1 else 'them'
        return f'Homeport cannot do {in_words(parts)} yet, and the game needs {it} to run.', f'You can try it all the same. If the game draws with {it}, it stops at its start.', True
    return None


def safe_inside(rel):
    """A path that stays inside the archive or folder."""
    rel = rel.replace('\\', '/')
    return not rel.startswith('/') and '..' not in rel.split('/')


def stored_zip(place):
    """Every file in the ZIP is stored without compression."""
    try:
        with zipfile.ZipFile(place) as z:
            infos = [i for i in z.infolist() if not i.is_dir()]
            return bool(infos) and all(i.compress_type == zipfile.ZIP_STORED for i in infos)
    except (OSError, zipfile.BadZipFile):
        return False


def start_of(place, rel, zipped, root):
    """The first 4 KB of a small file in the copy, or b''."""
    try:
        if zipped:
            with zipfile.ZipFile(place) as z, z.open(rel) as f:
                return f.read(4096)
        with open(os.path.join(root, rel), 'rb') as f:
            return f.read(4096)
    except (OSError, RuntimeError, NotImplementedError, KeyError, zipfile.BadZipFile):
        return b''


def examine(place, work, survey, listed):
    """`survey` gives the findings of one program, `listed` says (id, title, right version) of a program on the list."""
    name = os.path.basename(place.rstrip('/'))
    folder, zipped = os.path.isdir(place), not os.path.isdir(place) and zipfile.is_zipfile(place) and not place.lower().endswith('.exe')
    result = {'name': name, 'kind': 'folder' if folder else 'zip' if zipped else 'file', 'verdict': 'nothing', 'title': 'No Windows program in here',
              'advice': ['Choose the folder that holds the game\'s .exe.'], 'game': None, 'programs': [],
              'layers': [], 'steps': [], 'tools': []}
    if not folder and not zipped and not place.lower().endswith('.exe'):
        head, tail = probe_file(place)
        key = magic_of(head, tail) or FALLBACK_EXT.get(os.path.splitext(place)[1].lower())
        if key:
            kind, words = FORMATS[key][:2]
            result.update(verdict='unpack', title=f'This is {words}', advice=[OPEN[kind]])
            add_plan(result, [_layer(name, key)])
        elif looks_script(name, head):
            result.update(verdict='unpack', title='This is a script, not the game',
                          advice=['Do not run it. Repacks use scripts to change Windows settings.'])
            add_plan(result, [_layer(name, 'script')])
        return result
    files = listing(place)
    programs = in_order((n, s) for n, s in files if safe_inside(n) and n.lower().endswith('.exe') and not os.path.basename(n).startswith('._') and s <= LARGEST)[:8]
    program_names = {n for n, _ in programs}
    candidates = []
    for rel, _ in files:
        if len(candidates) >= MAX_LOOK:
            break
        base = os.path.basename(rel)
        if not safe_inside(rel):
            continue
        if rel in program_names or rel.count('/') <= 1 or is_step(base) or DECOY.search(base) or is_readme(rel):
            candidates.append(rel)
    for rel in program_names:
        if rel not in candidates:
            candidates.append(rel)
    if folder:
        root = place
    elif place.lower().endswith('.exe'):
        root = os.path.dirname(place)
    else:
        root = None
    probes, smalls = {}, {}
    if zipped:
        with zipfile.ZipFile(place) as z:
            infos = {i.filename: i for i in z.infolist() if not i.is_dir()}
            for rel in candidates:
                info = infos.get(rel)
                if info is None:
                    continue
                probes[rel] = zip_probe(z, info)
                if is_readme(rel) and info.file_size <= 65536 and len(smalls) < 8:
                    try:
                        with z.open(info) as f:
                            smalls[rel] = f.read(4096)
                    except (OSError, RuntimeError, NotImplementedError, zipfile.BadZipFile):
                        pass
    else:
        for rel in candidates:
            path = os.path.join(root, rel) if rel != name or folder else place
            probes[rel] = probe_file(path)
            if is_readme(rel) and len(smalls) < 8:
                try:
                    if os.path.getsize(path) <= 65536:
                        with open(path, 'rb') as f:
                            smalls[rel] = f.read(4096)
                except OSError:
                    pass
    by_file, all_layers = {}, []
    for rel in candidates:
        head, tail = probes.get(rel, (b'', b''))
        entries = classify(rel, head, tail)
        if not entries and rel.count('/') <= 1:
            key = FALLBACK_EXT.get(os.path.splitext(rel)[1].lower())
            if key:
                entries = [_layer(rel, key)]
        by_file[rel] = entries
        all_layers += entries
    if zipped and all_layers and stored_zip(place):
        all_layers.insert(0, _layer(name, 'storezip'))
    hints = [(rel, text) for rel, data in smalls.items() if (text := password_hint(rel, data))]
    blocked = {rel for rel in program_names if by_file.get(rel)}
    needed = [rel for rel, _ in programs if rel not in blocked]
    if zipped and needed:
        root = from_zip(place, files, set(needed), work)
    for inside, size in [(n, s) for n, s in programs if n in set(needed)]:
        known = listed(os.path.join(root, inside))
        if known:
            game, title, right = known
            words = [f'{title} is on the list. Homeport can make it into a Mac app now.'] if right else [f'Homeport was tried with {title}, but not with this version of it. It can make it all the same.']
            result.update(verdict='listed' if right else 'version', title=f'This is {title}' if right else f'Another version of {title}', advice=words, game=game)
            if right:
                result['programs'] = [program(os.path.join(root, inside), inside, size, survey, files)]
                if (why := refusal(result['programs'][0]['found'])) and not why[2]:
                    result.update(verdict='work', title=f'{title} cannot be made now', advice=[f'{why[0]} {why[1]}'])
                return result
    games = [(n, s) for n, s in programs if n in set(needed) and not rank(n, s)[0] and not rank(n, s)[1]]
    if result['game']:
        chosen = games[:1] or [(n, s) for n, s in programs if n in set(needed)][:1]
        result['programs'] = [program(os.path.join(root, n), n, s, survey, files) for n, s in chosen]
        return result
    windows = [n for n, s in games if program_kind(probes.get(n, (b'',))[0])]
    if all(e['key'] == 'script' for e in all_layers) and (other := other_machines.what([n for n, _ in files], windows)):
        result.update(verdict='work', title=other[0], advice=other[1])
        return result
    repack_names = any(is_step(rel) or
                       (rel.count('/') <= 1 and os.path.basename(rel).lower() in ('data_xe.bin', 'data_so.bin')) for rel, _ in files)
    packs = [entry for entry in all_layers if entry['kind'] != 'decoy']
    # Many games come with a script of their own. One says something only when no game lies loose, or when most of the copy is still packed.
    sizes = dict(files)
    mostly_packed = 2 * sum(sizes.get(rel, 0) for rel in {e['name'] for e in packs} if not aside(rel)) > sum(sizes.values())
    repack_layers = any(entry['key'] in ('defender', 'decoy', 'step') or entry['key'] == 'script' and (not games or mostly_packed) for entry in all_layers)
    if repack_names or repack_layers:
        result.update(verdict='unpack', title='This is a repack, not the game', advice=[
            'Do not run its steps, here or on a PC. Packages like this often carry tools that switch off virus protection.',
            'Use your own copy: the installed folder from a PC, your disc, or a shop that sells the game without protection.'])
        add_plan(result, all_layers, hints)
        return result
    if packs and not games:
        primary = packs[0]
        kind = FORMATS[primary['key']][0]
        result.update(verdict='unpack', title=f'The game is still packed: {os.path.basename(primary["name"])} is {primary["format"]}',
                      advice=[OPEN[kind]])
        add_plan(result, all_layers, hints)
        return result
    chosen = games[:3] if games else ([] if packs else programs[:1])
    for n, s in chosen:
        this = program(os.path.join(root, n), n, s, survey, files)
        if not any(p['found'] == this['found'] for p in result['programs']):
            result['programs'].append(this)
    if (all_programs := result['programs']) and (game := next((p for p in all_programs[1:] if starts(all_programs[0], p)), None)):
        result['programs'] = [game] + [p for p in all_programs if p is not game]
    if result['verdict'] == 'nothing' and result['programs']:
        verdict, title, advice = judge(result['programs'][0]['found'])
        if verdict != 'maybe':      # a locked program beside it is most likely the game
            beside = [judge(p['found']) for p in result['programs'][1:] if p['path'].count('/') == result['programs'][0]['path'].count('/')]
            verdict, title, advice = next((j for j in beside if j[0] == 'never'), (verdict, title, advice))
        if verdict == 'maybe' and (more := rpg_maker.advice([n for n, _ in files], lambda rel: start_of(place, rel, zipped, root))):
            title, advice = rpg_maker.NEEDS, more + advice
        result.update(verdict=verdict, title=title, advice=advice)
    return result
