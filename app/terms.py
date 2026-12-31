"""The terms that a game comes with, read before its package is opened. A Windows installer shows them on a page with "I agree"; Homeport never
runs an installer, so it shows that text itself and waits. It never agrees for the player. Texts come out of the package's own bytes:

    Inno Setup      its header holds the text of that page
    NSIS            so does its header, among the texts of its pages
    MSI             the text in a dialog that can be scrolled
    any other       a file called licence, EULA or terms, on the installer's disc or beside the game

A licence that asks nothing of who plays (GPL, MIT and the like) is not asked about. What was agreed to is kept by the text's SHA-256."""
import hashlib, html, json, lzma, os, re, struct, sys, time, zlib
import peel_formats as formats

LARGEST = 1 << 20
NAMES = re.compile(r'(?i)^(?!.*(third|party|3rd|font|ogg|vorbis|sdl|lua|zlib|png|openal))(.*[ _.-])?(eula|licen[cs]e|licen[cs]e[ _-]?agreement|terms([ _-]of[ _-](use|service))?|agreement|lizenz|licencia|licenza)([ _.-].*)?\.(txt|rtf|html?|md)$')
ABOUT = re.compile(r'(?i)licen[cs]e|agree(ment)?\b|\bterms\b|copyright|lizenz|licencia|licenza|лиценз|соглашен|許諾|契約|许可|協議|协议')
BINDING = re.compile(r'(?i)\b(you|user) (must |hereby |also )?(agree|accept)|\bby (\w+, )?(installing|using|downloading|copying|opening|playing|clicking)|licen[cs]e agreement|terms of (use|service)|end[ -]user|\bdo not agree|stimmen sie|acepta|accetta|j.accepte|принима')
FREE = re.compile(r'(?i)^\W*(the )?(gnu (general|lesser general|library general|affero general) public licen[cs]e|(the )?mit licen[cs]e|(the )?zlib(/libpng)? licen[cs]e|(bsd )?[234]-clause bsd|apache licen[cs]e|mozilla public licen[cs]e|creative commons|cc0|(the )?unlicense|boost software licen[cs]e|(the )?artistic licen[cs]e)')
PERMISSIVE = re.compile(r'(?i)permission is (hereby )?granted, free of charge|redistribution and use in source and binary forms|permission is granted to anyone to use this software for any purpose|free and unencumbered software released into the public domain')


# -- Texts ----------------------------------------------------------------------------------------------------------

def plain(text):
    """RTF or HTML as plain text, with the lines as they are."""
    text = text.lstrip('\ufeff')
    if text.lstrip().startswith('{\\rtf'):
        return from_rtf(text)
    if re.match(r'(?is)\s*(<!doctype|<html|<head|<body)', text):
        text = re.sub(r'(?is)<(script|style|head)\b.*?</\1>', '', text)
        text = html.unescape(re.sub(r'<[^>]*>', '', re.sub(r'(?i)<(br|/p|/h\d|/li|/tr|/div)[^>]*>', '\n', text)))
    return re.sub(r'\n{3,}', '\n\n', text.replace('\r\n', '\n').replace('\r', '\n')).strip()


SKIPPED = {'fonttbl', 'colortbl', 'stylesheet', 'info', 'pict', 'object', 'header', 'footer', 'listtable', 'listoverridetable', 'generator', 'themedata', 'datastore', 'latentstyles', 'xmlnstbl'}


def from_rtf(text):
    out, stack, skip, after, passing, encoding = [], [], False, 1, 0, 'cp1252'
    for m in re.finditer(r"\\([a-z]{1,32})(-?\d{1,10})? ?|\\'([0-9a-fA-F]{2})|\\([^a-z])|([{}])|[\r\n]+|(.)", text, re.S):
        word, number, byte, sign, brace, letter = m.groups()
        if brace:
            if brace == '{':
                stack.append((skip, after))
            elif stack:
                skip, after = stack.pop()
            passing = 0
        elif sign == '*':
            skip = True
        elif word in SKIPPED:
            skip = True
        elif word == 'uc':
            after = min(int(number or 1), 8)
        elif word == 'ansicpg' and number:
            try:
                b'x'.decode('cp' + number)
                encoding = 'cp' + number
            except LookupError:
                pass
        elif skip:
            continue
        elif word == 'u' and number:
            out.append(chr(int(number) & 0xffff))
            passing = after
        elif word in ('par', 'line', 'row', 'sect', 'page'):
            out.append('\n')
        elif word in ('tab', 'cell'):
            out.append('\t')
        elif word:
            if (as_is := {'lquote': '\u2018', 'rquote': '\u2019', 'ldblquote': '\u201c', 'rdblquote': '\u201d', 'bullet': '\u2022', 'emdash': '\u2014', 'endash': '\u2013'}.get(word)):
                out.append(as_is)
        elif passing and (byte or letter):
            passing -= 1        # what stands there for a reader that does not know \u
        elif byte:
            out.append(bytes([int(byte, 16)]).decode(encoding, 'replace'))
        elif sign in ('\\', '{', '}'):
            out.append(sign)
        elif sign == '~':
            out.append(' ')
        elif letter:
            out.append(letter)
    return re.sub(r'\n{3,}', '\n\n', ''.join(out)).strip().encode('utf-16', 'surrogatepass').decode('utf-16', 'replace')


def is_text(text):
    odd = sum(1 for c in text[:4000] if not (c.isprintable() or c in '\r\n\t\f') or c == '\ufffd')
    return len(text) >= 60 and odd * 50 <= len(text[:4000]) and (text[:4000].count(' ') >= 8 or any('\u3000' <= c <= '\u9fff' for c in text[:400]))


def asks(text, page):
    """Whether a player has to agree to this. `page`: the installer has a page for it, so it wants an answer; a file only when it says so."""
    first = text[:200]
    if FREE.match(first) or PERMISSIVE.search(text[:3000]) and not BINDING.search(text):
        return False
    return bool(page or BINDING.search(text))


def best(texts):
    """Of the same page in several languages, the English one."""
    texts = [t for t in (plain(t) for t in texts) if is_text(t) and ABOUT.search(t)]
    english = [t for t in texts if len(re.findall(r'(?i)\b(the|of|you|and|this|not|to)\b', t[:3000])) * 12 > len(t[:3000].split())]
    return (english or texts or [None])[0]


# -- Where installers keep them ---------------------------------------------------------------------------------------

def inno(path):
    """The page's text has its length before it in the header, for each language again when they differ."""
    size, found = os.path.getsize(path), []
    with open(path, 'rb') as f:
        header = next((h for at in list(formats._inno_marks(f, size))[:16] if (h := formats._inno_header(f, at, size))), b'')
    end = 0
    for m in re.finditer(rb'(?=(..[\x00-\x0f]\x00))[\s\S]', header, re.S):
        at = m.start()
        length = struct.unpack_from('<I', header, at)[0]
        if at < end or not 60 <= length <= min(LARGEST, len(header) - at - 4):
            continue
        raw = header[at + 4:at + 4 + length]
        if raw.count(b'\0') * 3 > length or b'\0' in raw and raw.count(b'\0', 0, 400) < 100:
            continue
        text = formats.decode_text(raw) if b'\0' not in raw else raw.decode('utf-16-le', 'replace')
        if is_text(text) and len(ABOUT.findall(text)) > 1:
            found.append(text)
            end = at + 4 + length
    return best(found)


def nsis_header(path):
    """The unpacked header of an NSIS installer, or b''. LZMA and deflate; NSIS's own kind of bzip2 is not read."""
    size = os.path.getsize(path)
    with open(path, 'rb') as f:
        for at in range(0, min(size, 64 << 20), 512):
            f.seek(at)
            head = f.read(28)
            if len(head) == 28 and head[4:20] == b'\xef\xbe\xad\xdeNullsoftInst':
                break
        else:
            return b''
        length = struct.unpack_from('<I', head, 20)[0]
        data = f.read(min(32 << 20, size))
    if not 0 < length <= 32 << 20 or len(data) < 16:
        return b''
    packed = lambda at: data[at] == 0x5d and data[at + 1:at + 3] == b'\0\0'
    whole = packed(0) or packed(1) or data[3] != 0x80       # one stream for all, which starts with the header's length
    if not whole:
        data = data[4:4 + (struct.unpack_from('<I', data)[0] & 0x7fffffff)]
    more = length + (4 if whole else 0)
    for start in (0, 1):                # a byte may say first whether machine code was changed to pack better
        if len(data) > 16 and packed(start):
            try:
                out = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=[{'id': lzma.FILTER_LZMA1, 'dict_size': min(max(4096, struct.unpack_from('<I', data, start + 1)[0]), 256 << 20), 'lc': 3, 'lp': 0, 'pb': 2}]).decompress(data[start + 5:], more)
            except lzma.LZMAError:
                return b''
            return out[4 if whole else 0:]
    try:
        return zlib.decompressobj(-15).decompress(data, more)[4 if whole else 0:]
    except zlib.error:
        return b''


def nsis(path):
    """A page's text starts with a byte that says whether it is plain (1) or RTF (2)."""
    header = nsis_header(path)
    found = [formats.decode_text(m.group(1)) for m in re.finditer(rb'\x00[\x01\x02]([^\x00]{60,%d})(?=\x00)' % 65535, header)]
    for at in (0, 1):
        wide = header[at:len(header) - (len(header) - at) % 2].decode('utf-16-le', 'replace')
        found += [m.group(1) for m in re.finditer('\0[\x01\x02\x11]([^\0]{60,65535})(?=\0)', wide)]
    return best(found)


def msi(path):
    rows = formats._msi_tables(path, {'Control': ('Type', 'Text')})['Control']
    return best([text for kind, text in rows if kind == 'ScrollableText' and text])


READERS = {'inno': inno, 'innonew': inno, 'nsis': nsis, 'msi': msi}


def beside(folder):
    """[(name, text)] of the files with terms at the top of a disc or a game, and one folder down."""
    found = []
    try:
        folders = [folder] + sorted(e.path for e in os.scandir(folder) if e.is_dir(follow_symlinks=False))[:200]
        for place in folders:
            for name in sorted(os.listdir(place))[:5000]:
                path = os.path.join(place, name)
                if NAMES.match(name) and os.path.isfile(path) and not os.path.islink(path) and os.path.getsize(path) <= LARGEST:
                    with open(path, 'rb') as f:
                        found.append((name, plain(formats.decode_text(f.read()))))
    except OSError:
        pass
    return [(name, text) for name, text in found if is_text(text)]


# -- Asking ------------------------------------------------------------------------------------------------------------

class Asker:
    """`listen` gives the next line of the answer, '' when nobody is there: then nothing was agreed to."""
    def __init__(self, say, support=None, agreed=(), listen=sys.stdin.readline):
        self.say, self.listen, self.agreed = say, listen, set(agreed)
        self.file = os.path.join(support or os.path.join(os.path.expanduser('~'), 'Library', 'Application Support'), 'Homeport', 'agreed-terms.txt')
        try:
            with open(self.file, encoding='utf-8') as f:
                self.agreed |= {line.split('\t')[0] for line in f}
        except (OSError, UnicodeDecodeError):
            pass

    def package(self, item):
        """Before `item` (peel.Item) is opened: the text of its page, else what lies beside it on its disc."""
        try:
            text = READERS[item.kind](item.path) if item.kind in READERS else None
        except (formats.FormatError, struct.error, IndexError, ValueError, OSError, MemoryError):
            text = None
        if text:
            self.ask(item.name, text, True)
        elif item.kind in ('installshield_cab', 'installshield', 'setupfactory', 'advinst'):
            self.folder(os.path.dirname(item.path))

    def folder(self, place):
        for name, text in beside(place):
            self.ask(name, text, False)

    def ask(self, name, text, page):
        if not asks(text, page):
            return
        this = hashlib.sha256(' '.join(text.split()).encode()).hexdigest()
        if this in self.agreed:
            return
        self.say(step='Waiting for you to read the terms', terms={'id': this, 'name': name, 'text': text[:400000]})
        if self.listen().strip() != 'agreed ' + this:
            self.say(error='You did not agree to the terms, so nothing was made.', detail=f'They are in {name}. To agree without the window: --agreed {this}')
            raise SystemExit(1)
        self.agreed.add(this)
        os.makedirs(os.path.dirname(self.file), exist_ok=True)
        with open(self.file, 'a', encoding='utf-8') as f:
            f.write(f'{this}\t{time.strftime("%Y-%m-%d")}\t{" ".join(name.split())}\n')


asker = None        # make_game.py sets it for a player; a tool that only looks asks nothing


def begin(say, support, agreed):
    """`agreed` is None for a command that only looks: that one asks nothing."""
    global asker
    asker = None if agreed is None else Asker(say, support, agreed)


def before(item):
    if asker:
        asker.package(item)


def in_game(folder):
    if asker:
        asker.folder(folder)
