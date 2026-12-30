"""Opens a Windows program or DLL that was packed with UPX, a free packer that anyone may use and that its own tool undoes.

    unpacked(data)    the file as it was before, or `data` itself when nothing packed it

Written from what every packed file carries: the loader in it, whose machine code says how to undo each step, and the data that it
reads. Nothing here is UPX's own code. A packed file holds
- the first bytes of its image as empty room, and the packed bytes behind them, after a header that starts with "UPX!";
- when those are unpacked: the old image from its first section on, with calls turned into places that pack better, addresses turned
  round, and the tables of imports, relocations, exports and resources taken out;
- behind that image: lists of the imports and the relocations, then the old PE header with its section table and where those lists are;
- exports, icons, the version and the manifest left readable in the packed file, so that Windows can show them.

A packed file that somebody changed so that UPX's own tool refuses it is protected on purpose. That is said, and it stays closed."""
import lzma, re, struct, zlib

NRV2B, NRV2D, NRV2E, LZMA = 2, 5, 8, 14
PE32, PE64 = 9, 36
HEADER = 32
RELOCS_STRIPPED = 1
EXPORTS, IMPORTS, RESOURCES, RELOCATIONS = 0, 1, 2, 5


class Refused(Exception):
    """Why a packed file stays closed."""


class Changed(Refused):
    """Somebody made sure that it does."""
    def __init__(self):
        super().__init__('packed with UPX and then changed so that it cannot be unpacked, which protections do: use a copy without that')


class Pe:
    """The parts of a PE header that matter here, at a place in some bytes."""

    def __init__(self, data, at):
        if data[at:at + 4] != b'PE\0\0':
            raise Refused('its old header is damaged')
        self.data, self.at = data, at
        self.machine, self.count, _, _, _, optional, self.flags = struct.unpack_from('<HHIIIHH', data, at + 4)
        self.optional = at + 24
        self.wide = struct.unpack_from('<H', data, self.optional)[0] == 0x20b
        self.code_size, = struct.unpack_from('<I', data, self.optional + 4)
        self.code_start, = struct.unpack_from('<I', data, self.optional + 20)
        self.base, = struct.unpack_from('<Q' if self.wide else '<I', data, self.optional + (24 if self.wide else 28))
        self.image_size, self.headers_size = struct.unpack_from('<II', data, self.optional + 56)
        self.directories = self.optional + (112 if self.wide else 96)
        self.directory_count, = struct.unpack_from('<I', data, self.directories - 4)
        self.table = self.optional + optional
        self.end = self.table + 40 * self.count
        if self.end > len(data):
            raise Refused('its header is cut short')
        self.names = [data[i:i + 8].rstrip(b'\0') for i in range(self.table, self.end, 40)]
        # virtual size, address, size in the file, place in the file
        self.sections = [struct.unpack_from('<IIII', data, i + 8) for i in range(self.table, self.end, 40)]

    def directory(self, number):
        return struct.unpack_from('<II', self.data, self.directories + 8 * number) if number < self.directory_count else (0, 0)

    def read(self, address, size):
        """Bytes of the image, from the file."""
        for virtual, start, length, place in self.sections:
            if start <= address and address + size <= start + length:
                return self.data[place + address - start:place + address - start + size]
        raise Refused('it points outside itself')


def header_of(data):
    """The PE header of a program or DLL, or None for any other file."""
    if len(data) < 0x40 or data[:2] != b'MZ':
        return None
    at, = struct.unpack_from('<I', data, 0x3c)
    if data[at:at + 4] != b'PE\0\0' or at + 0x100 > len(data):
        return None
    try:
        return Pe(data, at)
    except (Refused, struct.error):
        return None


def pack_header(data, pe):
    """Where UPX's own header is, or -1. The packed bytes follow it. It lies behind the section table, and may reach into the first section."""
    return data.find(b'UPX!', pe.end, max(pe.end, min([place for _, _, size, place in pe.sections if size], default=0)) + HEADER)


def is_packed(data):
    pe = header_of(data)
    return bool(pe) and (any(re.fullmatch(rb'(?i)\.?upx\d', name) for name in pe.names) or pack_header(data, pe) >= 0)


# -- The packed bytes ----------------------------------------------------------------------------------

def expand(source, size, method):
    """The NRV methods: single bytes and copies of what came before, told apart by bits that come in groups of 32 between the bytes."""
    out, at, word, far = bytearray(), 0, 0, 0xd00 if method == NRV2B else 0x500
    last = 1    # how far back the last copy was taken from

    def bit():
        nonlocal at, word
        word <<= 1
        if not word & 0xffffffff:   # only the mark behind the last bit is left
            if at >= len(source):
                raise Refused('its packed bytes end early')
            word = int.from_bytes(source[at:at + 4], 'little') << 1 | 1
            at += 4
        found = word >> 32
        word &= 0xffffffff
        return found

    def number(value):
        """The bits after a leading one. After each, another bit says whether it was the last."""
        while True:
            value = 2 * value + bit()
            if bit():
                return value

    while True:
        while bit():
            out.append(source[at])
            at += 1
        distance = 2 + bit()
        while not bit():
            if method != NRV2B:
                distance = 2 * (distance - 1) + bit()
            distance = 2 * distance + bit()
        if distance == 2:   # the same distance again
            first = bit()
        else:
            distance = (distance - 3) << 8 | source[at]
            at += 1
            if distance == 0xffffffff:
                break
            if method == NRV2B:
                last, first = distance + 1, bit()
            else:
                last, first = (distance >> 1) + 1, 1 - (distance & 1)
        if method == NRV2E:
            length = 2 + (bit() if first else 2 + bit() if bit() else number(1) + 2)
        else:
            length = 2 * first + bit()
            length = 1 + (length or number(1) + 2)
        length += last > far
        start = len(out) - last
        if start < 0 or len(out) + length > size:
            raise Refused('its packed bytes are damaged')
        if last >= length:
            out += out[start:start + length]
        else:
            out += (bytes(out[start:]) * (length // last + 1))[:length]
    return bytes(out)


def expand_lzma(source, size):
    """Two bytes with LZMA's three settings, then LZMA without a header."""
    both, low = source[0] >> 3, source[1]
    settings = {'id': lzma.FILTER_LZMA1, 'dict_size': max(size, 4096), 'lc': low & 15, 'lp': low >> 4, 'pb': source[0] & 7}
    if settings['lc'] + settings['lp'] != both:
        raise Refused('its packed bytes are damaged')
    return lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=[settings]).decompress(source[2:], max_length=size)


CALL, JUMP, BOTH = rb'\xe8', rb'\xe9', rb'[\xe8\xe9]'
CONDITIONAL = rb'(?:[\xe8\xe9]|(?<=\x0f)[\x80-\x8f])'
FILTERS = {0x11: CALL, 0x12: JUMP, 0x13: BOTH, 0x14: CALL, 0x15: JUMP, 0x16: BOTH, 0x24: CALL, 0x25: JUMP, 0x26: BOTH, 0x46: BOTH, 0x49: CONDITIONAL}


def undo_calls(image, start, size, kind, mark):
    """Calls and jumps hold the place they lead to, which repeats, in place of the distance to it. Turn them back.

    `kind` says which instructions. Up to 0x13 the place is written as the processor would, from there on with its highest byte first.
    From 0x24 on that byte is `mark`, and an instruction without it was left alone."""
    if not kind:
        return
    if kind not in FILTERS:
        raise Refused(f'it was packed with a filter of UPX that Homeport does not know ({kind:#x})')
    order, marked = 'little' if kind < 0x14 else 'big', kind >= 0x24
    pattern = re.compile(FILTERS[kind] + (re.escape(bytes([mark])) + b'...' if marked else b'....'), re.S)
    at, end = start, min(start + size, len(image))
    done = start
    while found := pattern.search(image, at, end):
        place = found.start() + 1
        if image[place - 1] < 0xe8 and place - 1 == done:   # the byte before belongs to the call before
            at = place
            continue
        value = int.from_bytes(image[place + marked:place + 4], order)
        struct.pack_into('<I', image, place, (value - place) & 0xffffffff)
        at = done = place + 4


# -- The tables that were taken out --------------------------------------------------------------------

class Image:
    """The old image from its first section on. Tables only go where UPX left zeros for them."""

    def __init__(self, data, first, size):
        self.data, self.first, self.size = data, first, size
        self.more = b''     # what found no room in the image and goes behind it

    def free(self, address, size):
        at = address - self.first
        return 0 <= at <= len(self.data) - size and not any(self.data[at:at + size])

    def put(self, address, what, over=False):
        at = address - self.first
        if at < 0 or at + len(what) > len(self.data):
            raise Refused('one of its tables leads outside the program')
        there = self.data[at:at + len(what)]
        if any(there) and there != what and not over:
            raise Refused('one of its tables lies where something else is')
        self.data[at:at + len(what)] = what

    def number(self, address, form='<I'):
        return struct.unpack_from(form, self.data, address - self.first)[0]


def text_at(data, at):
    end = data.index(b'\0', at)
    return bytes(data[at:end])


def put_imports(image, old, packed, at, names):
    """Per library: where its name is in the packed file's own list, where its addresses go, and its calls by name or number."""
    row, slot = old.directory(IMPORTS)[0], 8 if old.wide else 4
    listed, data, libraries = packed.directory(IMPORTS)[0], image.data, []
    while name := struct.unpack_from('<I', data, at)[0]:
        slots, calls = image.first + struct.unpack_from('<I', data, at + 4)[0], []
        at += 8
        while kind := data[at]:
            if kind == 1:
                calls.append(text_at(data, at + 1))
                at += 2 + len(calls[-1])
            elif kind == 0xff:
                calls.append(struct.unpack_from('<H', data, at + 1)[0])
                at += 3
            else:
                raise Refused(f'it lists an import in a way that Homeport does not know ({kind:#x})')
        at += 1
        libraries.append((packed.text(listed + name), slots, calls))
    # The names go to one place, the libraries' first, or back to where the old tables still point.
    library_names = names
    names += sum(len(library) + 1 for library, _, _ in libraries)
    for library, slots, calls in libraries:
        if library_names:
            image.put(row + 12, struct.pack('<I', library_names))
            image.put(library_names, library + b'\0')
            library_names += len(library) + 1
        else:
            image.put(image.number(row + 12), library + b'\0')
        image.put(row + 16, struct.pack('<I', slots))
        for call in calls:
            if isinstance(call, int):
                value = call | 1 << 8 * slot - 1
            elif library_names:
                names += names & 1
                value = names
                image.put(value + 2, call + b'\0')
                names += len(call) + 3
            else:
                value = image.number(slots, '<Q' if old.wide else '<I')
                if image.free(value + 2, len(call) + 1):
                    image.put(value + 2, call + b'\0')
                else:   # UPX spoils the first of these addresses in some programs
                    value = image.size + len(image.more)
                    image.more += (b'\0\0' + call + b'\0\0')[:len(call) + 3 + (len(call) & 1)]
                    image.data[slots - image.first:slots - image.first + slot] = bytes(slot)
            image.put(slots, value.to_bytes(slot, 'little'))
            slots += slot
        row += 20


def put_relocations(image, old, at):
    """Steps from one address to the next. The addresses count from the first section, highest byte first. Returns the size of the table."""
    data, size = image.data, 8 if old.wide else 4
    place, blocks = -4, {}
    while step := data[at]:
        at += 1
        if step >= 0xf0:
            step = (step & 15) << 16 | struct.unpack_from('<H', data, at)[0]
            at += 2
            if not step:
                step, = struct.unpack_from('<I', data, at)
                at += 4
        place += step
        value = int.from_bytes(data[place:place + size], 'big') + old.base + image.first
        data[place:place + size] = (value & (1 << 8 * size) - 1).to_bytes(size, 'little')
        blocks.setdefault((image.first + place) & ~0xfff, []).append((10 if old.wide else 3) << 12 | (image.first + place) & 0xfff)
    table = b''
    for page, entries in blocks.items():
        entries += [0] * (len(entries) & 1)
        table += struct.pack(f'<II{len(entries)}H', page, 8 + 2 * len(entries), *entries)
    image.put(old.directory(RELOCATIONS)[0], table)
    return len(table)


def put_exports(image, old, packed):
    """The packed file has the exports in another place, with its addresses changed to that, unless they were left in the image."""
    (there, size), (here, room) = packed.directory(EXPORTS), old.directory(EXPORTS)
    if there < packed.sections[2][1] or not here or not image.free(here, 40):
        return
    head = bytearray(packed.read(there, 40))
    name, _, functions, names, addresses, name_list, numbers = struct.unpack_from('<7I', head, 12)
    places = list(struct.unpack(f'<{functions}I', packed.read(addresses, 4 * functions)))
    order = packed.read(numbers, 2 * names)
    texts = [packed.text(name)] + [packed.text(at) for at in struct.unpack(f'<{names}I', packed.read(name_list, 4 * names))]
    forwards = {i: packed.text(at) for i, at in enumerate(places) if there <= at < there + size}
    at = here + 40 + 4 * functions + 4 * names + 2 * names
    where, strings = [], b''
    for text in [*texts, *forwards.values()]:
        where.append(at + len(strings))
        strings += text + b'\0'
    for i, place in zip(forwards, where[len(texts):]):
        places[i] = place
    struct.pack_into('<7I', head, 12, where[0], *struct.unpack_from('<I', head, 16), functions, names, here + 40, here + 40 + 4 * functions, here + 40 + 4 * (functions + names))
    table = bytes(head) + struct.pack(f'<{functions + names}I', *places, *where[1:len(texts)]) + order + strings
    if len(table) > room:
        raise Refused('its list of exports has grown')
    image.put(here, table)


def put_resources(image, old, packed):
    """The packed file has the list of resources, and those that Windows shows. Each of these has its old address before it.
    The old list may still be in the image, in another order."""
    (there, _), (here, _) = packed.directory(RESOURCES), old.directory(RESOURCES)
    moved = packed.sections[2][1]
    if there < moved or not here:
        return
    gone = image.free(here + 12, 4)     # how many entries the first folder has

    def put(at, what):
        if gone:    # except for its names, which are written in the packed file's order here
            image.put(here + at, what, over=True)

    def folder(at, depth):
        count = sum(struct.unpack('<HH', packed.read(there + at + 12, 4)))
        rows = packed.read(there + at, 16 + 8 * count)
        put(at, rows)
        for name, target in struct.iter_unpack('<II', rows[16:]):
            if name >> 31:
                name &= 0x7fffffff
                length, = struct.unpack('<H', packed.read(there + name, 2))
                put(name, packed.read(there + name, 2 + 2 * length))
            if target >> 31:
                if depth == 8:
                    raise Refused('its list of resources goes round in a circle')
                folder(target & 0x7fffffff, depth + 1)
                continue
            place, size, page, spare = struct.unpack('<IIII', packed.read(there + target, 16))
            if place >= moved:
                what = packed.read(place, size)
                place, = struct.unpack('<I', packed.read(place - 4, 4))
                image.put(place, what)
            put(target, struct.pack('<IIII', place, size, page, spare))
    folder(0, 1)


class Packed(Pe):
    def text(self, address):
        for _, start, length, place in self.sections:
            if start <= address < start + length:
                return text_at(self.data[place + address - start:place + length], 0)
        raise Refused('it points outside itself')


# -- The whole file ------------------------------------------------------------------------------------

def open_image(data, packed, at):
    """The old image, still without its tables, by UPX's header at `at`."""
    version, kind, method = data[at + 4:at + 7]
    size, packed_size = struct.unpack_from('<II', data, at + 16)
    plain_sum, packed_sum = struct.unpack_from('<II', data, at + 8)
    source = data[at + HEADER:at + HEADER + packed_size]
    if sum(data[at + 4:at + HEADER - 1]) % 251 != data[at + HEADER - 1] or kind != (PE64 if packed.wide else PE32) or size > packed.image_size \
            or len(source) != packed_size or zlib.adler32(source) != packed_sum:
        raise Changed()
    if version < 11 or method not in (NRV2B, NRV2D, NRV2E, LZMA):
        raise Refused(f'it was packed by a kind of UPX that Homeport does not know (version {version}, method {method})')
    out = expand_lzma(source, size) if method == LZMA else expand(source, size, method)
    if len(out) != size or zlib.adler32(out) != plain_sum:
        raise Changed()
    return bytearray(out)


def unpacked(data):
    if not is_packed(data):
        return data
    packed = Packed(data, struct.unpack_from('<I', data, 0x3c)[0])
    at = pack_header(data, packed)
    if at < 0 or len(packed.sections) < 3 or not all(name.startswith(b'UPX') for name in packed.names[:2]):
        raise Changed()
    try:
        return rebuild(data, packed, at)
    except (struct.error, IndexError, ValueError, lzma.LZMAError):
        raise Refused('it is packed with UPX and damaged')


def rebuild(data, packed, at):
    out = open_image(data, packed, at)
    old = Pe(out, struct.unpack_from('<I', out, len(out) - 4)[0])
    image = Image(out, packed.sections[0][1], old.image_size)
    undo_calls(out, old.code_start - image.first, old.code_size, data[at + 28], data[at + 29])
    # Behind the section table: where the lists are. Each of the two is only there when the program had such a table.
    more, header = old.end, bytearray(out[old.at:old.end])
    if old.directory(IMPORTS)[0]:
        put_imports(image, old, packed, *struct.unpack_from('<II', out, more))
        more += 8
    relocations = old.directories - old.at + 8 * RELOCATIONS
    if old.directory(RELOCATIONS)[1]:
        if packed.flags & RELOCS_STRIPPED:
            struct.pack_into('<II', header, relocations, 0, 0)
            struct.pack_into('<H', header, 22, old.flags | RELOCS_STRIPPED)
        else:
            place, short = struct.unpack_from('<IB', out, more)
            if short & 6:
                raise Refused('it has relocations for 16 bits, which Homeport does not know')
            struct.pack_into('<I', header, relocations + 4, put_relocations(image, old, place))
    put_exports(image, old, packed)
    put_resources(image, old, packed)
    return write(data, packed, old, image, header)


def write(data, packed, old, image, header):
    """The file with its old sections, and what lay behind the packed one."""
    end = max([old.headers_size] + [place + size for _, _, size, place in old.sections if size])
    if end > 0x40000000 or packed.at + len(header) > min([place for _, _, size, place in old.sections if size], default=end):
        raise Refused('its old header is damaged')
    out, sections = bytearray(end), dict(enumerate(old.sections))
    if image.more:  # the last section grows, and goes to the end of the file
        last = max(sections, key=lambda n: sections[n][1])
        start = sections[last][1]
        whole = image.data[start - image.first:image.size - image.first] + image.more
        sections[last] = len(whole), start, 0, 0
        struct.pack_into('<IIII', header, old.table - old.at + 40 * last + 8, len(whole), start, len(whole), end)
        struct.pack_into('<I', header, old.optional - old.at + 56, image.size + (len(image.more) + 0xfff & ~0xfff))
        out += whole + bytes(-len(whole) % 512)
    out[:packed.at] = data[:packed.at]
    out[packed.at:packed.at + len(header)] = header
    for _, start, size, place in sections.values():
        part = image.data[start - image.first:start - image.first + size] if start >= image.first else b''
        out[place:place + len(part)] = part
    behind = max(place + size for _, _, size, place in packed.sections)
    return bytes(out + data[behind:])
