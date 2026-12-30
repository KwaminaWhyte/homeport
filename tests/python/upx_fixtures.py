"""Packs made-up programs the way UPX does, for test_upx.py. Only the data is there: nothing here has a loader, so nothing here runs.

    upx_fixtures.py file...    packs these in place"""
import lzma, struct, sys, zlib

NRV2B, NRV2D, NRV2E, LZMA = 2, 5, 8, 14


class Bits:
    """Bytes with groups of 32 bits between them. A group's place is taken when its first bit comes."""
    def __init__(self):
        self.out, self.at, self.left = bytearray(), 0, 0

    def bit(self, value):
        if not self.left:
            self.at, self.left = len(self.out), 32
            self.out += bytes(4)
        self.left -= 1
        if value:
            word, = struct.unpack_from('<I', self.out, self.at)
            struct.pack_into('<I', self.out, self.at, word | 1 << self.left)

    def number(self, value):
        """The bits after the leading one. After each comes a bit that says whether it was the last."""
        for i in range(value.bit_length() - 2, -1, -1):
            self.bit(value >> i & 1)
            self.bit(i == 0)

    def pairs(self, value):
        """The same with two bits at a time, as NRV2D and NRV2E write distances."""
        if value > 3:
            self.pairs((value >> 2) + 1)
            self.bit(0)
            self.bit(value >> 1 & 1)
        self.bit(value & 1)


def compress(data, method):
    if method == LZMA:
        packer = lzma.LZMACompressor(lzma.FORMAT_RAW, filters=[{'id': lzma.FILTER_LZMA1, 'dict_size': 1 << 20, 'lc': 3, 'lp': 0, 'pb': 2}])
        return bytes([3 << 3 | 2, 0 << 4 | 3]) + packer.compress(data) + packer.flush()
    bits, seen, last, at, far = Bits(), {}, 1, 0, 0xd00 if method == NRV2B else 0x500

    def copy(distance, length):
        nonlocal last
        length -= distance > far
        first = int(length < 4) if method == NRV2E else int(length in (3, 4))
        bits.bit(0)
        if distance == last:
            bits.pairs(2) if method != NRV2B else bits.number(2)
            if method != NRV2B:
                bits.bit(1)
            bits.bit(first)
        else:
            value = distance - 1 if method == NRV2B else (distance - 1) << 1 | (1 - first)
            bits.pairs((value >> 8) + 3) if method != NRV2B else bits.number((value >> 8) + 3)
            if method != NRV2B:
                bits.bit(1)
            bits.out.append(value & 255)
            if method == NRV2B:
                bits.bit(first)
            last = distance
        if method == NRV2E:
            if not first:
                bits.bit(length < 6)
            bits.bit(length & 1) if length < 6 else bits.number(length - 4)
        else:
            bits.bit(length < 5 and length - 1 & 1)
            if length >= 5:
                bits.number(length - 3)

    while at < len(data):
        length, before = 0, seen.get(data[at:at + 4])
        if before is not None:
            while at + length < len(data) and data[before + length] == data[at + length]:
                length += 1
        for i in range(at, at + max(length, 1)):
            seen[data[i:i + 4]] = i
        if length >= 4:
            copy(at - before, length)
            at += length
        else:
            bits.bit(1)
            bits.out.append(data[at])
            at += 1
    bits.bit(0)
    value = 0x1000002
    bits.pairs(value) if method != NRV2B else bits.number(value)
    if method != NRV2B:
        bits.bit(1)
    bits.out.append(255)
    return bytes(bits.out)


def filtered(image, start, size, kind, mark):
    """Turns the distance in each call into the place that it leads to."""
    at = start
    while at + 5 <= start + size:
        if image[at] in {1: (0xe8,), 2: (0xe9,), 0: (0xe8, 0xe9)}[0 if kind == 0x49 else kind % 16 % 3] or kind == 0x49 and at and image[at - 1] == 15 and image[at] >> 4 == 8:
            place = struct.unpack_from('<I', image, at + 1)[0] + at + 1 & 0xffffffff
            if kind >= 0x24 and place >= 1 << 24:   # it leads outside, and is left alone
                assert image[at + 1] != mark
                at += 1
                continue
            if kind >= 0x24:
                place |= mark << 24
            image[at + 1:at + 5] = place.to_bytes(4, 'little' if kind < 0x14 else 'big')
            at += 5
        else:
            at += 1


def add_tables(data, strings, addresses):
    """`data` with one more section: resources, which are `strings` {number: bytes} of type 10, and relocations of `addresses`."""
    pe, = struct.unpack_from('<I', data, 0x3c)
    data, count, at = bytearray(data), struct.unpack_from('<H', data, pe + 6)[0], struct.unpack_from('<I', data, pe + 24 + 56)[0]
    table = pe + 24 + struct.unpack_from('<H', data, pe + 20)[0] + 40 * count
    folder = lambda *rows: struct.pack('<IIHHHH', 0, 0, 0, 0, 0, len(rows)) + b''.join(struct.pack('<II', *row) for row in rows)
    names = 24
    leaves, places = names + 16 + 8 * len(strings), []
    tree = folder((10, names | 1 << 31)) + folder(*((n, leaves + 40 * i | 1 << 31) for i, n in enumerate(strings)))
    texts, end = b'', leaves + 40 * len(strings)
    for i, text in enumerate(strings.values()):
        tree += folder((1033, leaves + 40 * i + 24)) + struct.pack('<IIII', at + end + len(texts), len(text), 0, 0)
        texts += text + bytes(4)
    section = tree + texts
    section += bytes(-len(section) % 4)
    pages = {}
    for a in addresses:
        pages.setdefault(a & ~0xfff, []).append(0x3000 | a & 0xfff)
    relocations = b''.join(struct.pack(f'<II{len(e) + len(e) % 2}H', page, 8 + 2 * (len(e) + len(e) % 2), *e, *[0] * (len(e) % 2)) for page, e in pages.items())
    directories = pe + 24 + 96
    struct.pack_into('<II', data, directories + 16, at, len(section))
    struct.pack_into('<II', data, directories + 40, at + len(section), len(relocations))
    section += relocations
    place = len(data)
    data[table:table + 40] = struct.pack('<8sIIIIIIHHI', b'.more', len(section), at, len(section), place, 0, 0, 0, 0, 0x40000040)
    struct.pack_into('<H', data, pe + 6, count + 1)
    struct.pack_into('<I', data, pe + 24 + 56, at + (len(section) + 0xfff & ~0xfff))
    return bytes(data + section)


def pack(data, method=NRV2E, kind=0x26, mark=0x77, names=0):
    """`data` packed. With `names`, an address with room, the import lists are taken out; without, only their texts are."""
    pe, = struct.unpack_from('<I', data, 0x3c)
    count, optional = struct.unpack_from('<H', data, pe + 6)[0], struct.unpack_from('<H', data, pe + 20)[0]
    wide = struct.unpack_from('<H', data, pe + 24)[0] == 0x20b
    directories, table, slot = pe + 24 + (112 if wide else 96), pe + 24 + optional, 8 if wide else 4
    base, = struct.unpack_from('<Q' if wide else '<I', data, pe + 24 + (24 if wide else 28))
    size, = struct.unpack_from('<I', data, pe + 24 + 56)
    code, = struct.unpack_from('<I', data, pe + 24 + 4)
    directory = lambda n: struct.unpack_from('<II', data, directories + 8 * n)
    sections = [struct.unpack_from('<IIII', data, i + 8) for i in range(table, table + 40 * count, 40)]
    first = sections[0][1]
    image = bytearray(size - first)
    for _, start, length, place in sections:
        image[start - first:start - first + length] = data[place:place + length]
    number = lambda at, form='<I': struct.unpack_from(form, image, at - first)[0]
    text = lambda at: bytes(image[at - first:image.index(0, at - first)])

    def clear(at, length):
        image[at - first:at - first + length] = bytes(length)

    extra, third, third_at = bytearray(), bytearray(), size + 0x10000
    has_imports, has_exports, has_relocations = directory(1)[0], directory(0)[0], directory(5)[0]
    if has_imports:
        rows, libraries = has_imports, []
        while number(rows + 12):
            libraries.append(rows)
            rows += 20
        third += bytes(20 * (len(libraries) + 1))
        for row in libraries:
            struct.pack_into('<I', third, 20 * libraries.index(row) + 12, third_at + len(third))
            extra += struct.pack('<II', len(third), number(row + 16) - first)
            third += text(number(row + 12)) + b'\0'
            clear(number(row + 12), len(text(number(row + 12))))
            at, lookup = number(row + 16), number(row)
            while value := number(at, '<Q' if wide else '<I'):
                if value >> 8 * slot - 1:
                    extra += b'\xff' + struct.pack('<H', value & 0xffff)
                    clear(at, slot)
                else:
                    extra += b'\1' + text(value + 2) + b'\0'
                    clear(value + 2, len(text(value + 2)))
                    if names:
                        clear(at, slot)
                if lookup:
                    clear(lookup, slot)
                    lookup += slot
                at += slot
            extra.append(0)
            clear(row, 20) if names else (clear(row, 4), clear(row + 16, 4))
        extra += bytes(4)
    steps = bytearray()
    if has_relocations:
        at, end, before = has_relocations, sum(directory(5)), first - 4
        while at < end:
            page, length = number(at), number(at + 4)
            for i in range(8, length, 2):
                entry = number(at + i, '<H')
                if not entry:
                    continue
                place = page + (entry & 0xfff)
                value = number(place, '<Q' if wide else '<I') - base - first
                image[place - first:place - first + slot] = value.to_bytes(slot, 'big')
                step, before = place - before, place
                steps += bytes([step]) if step < 0xf0 else struct.pack('<BH', 0xf0 | step >> 16, step & 0xffff) if step < 1 << 20 else struct.pack('<BHI', 0xf0, 0, step)
            at += length
        clear(has_relocations, end - has_relocations)
        steps.append(0)
    exports_at = third_at + len(third)
    if has_exports:
        moved = bytearray(image[has_exports - first:sum(directory(0)) - first])
        by = exports_at - has_exports
        functions, texts = struct.unpack_from('<II', moved, 20)
        for at in [12, 28, 32, 36]:
            struct.pack_into('<I', moved, at, struct.unpack_from('<I', moved, at)[0] + by)
        for i in range(texts):
            at = number(has_exports + 32) - has_exports + 4 * i
            struct.pack_into('<I', moved, at, struct.unpack_from('<I', moved, at)[0] + by)
        for i in range(functions):
            at = number(has_exports + 28) - has_exports + 4 * i
            if has_exports <= struct.unpack_from('<I', moved, at)[0] < sum(directory(0)):   # a forwarder
                struct.pack_into('<I', moved, at, struct.unpack_from('<I', moved, at)[0] + by)
        third += moved
        clear(has_exports, directory(0)[1])
    resources_at, has_resources = third_at + len(third), directory(2)[0]
    if has_resources:
        tree, leaves, todo = bytearray(image[has_resources - first:sum(directory(2)) - first]), [], [0]
        while todo:
            at = todo.pop()
            for i in range(struct.unpack_from('<H', tree, at + 14)[0]):
                to, = struct.unpack_from('<I', tree, at + 20 + 8 * i)
                (todo if to >> 31 else leaves).append(to & 0x7fffffff)
        ends = max(leaves) + 16
        clear(has_resources, ends)
        third += tree[:ends]
        for leaf in leaves[::2]:    # every other one is there for Windows to see, with its old address before it
            place, length = struct.unpack_from('<II', tree, leaf)
            third += struct.pack('<I', place)
            struct.pack_into('<I', third, resources_at - third_at + leaf, third_at + len(third))
            third += image[place - first:place - first + length]
            clear(place, length)
    if kind:
        filtered(image, 0, code, kind, mark)
    body = image + bytes(4)
    listed, body = len(body), body + extra
    steps_at, body = len(body), body + steps
    header_at = len(body)
    body += data[pe:table + 40 * count]
    if has_imports:
        body += struct.pack('<II', listed, names)
    if has_relocations:
        body += struct.pack('<IB', steps_at, 0)
    body += struct.pack('<I', header_at)
    body = bytes(body)
    packed = compress(body, method)

    head = bytearray(data[:pe]) + data[pe:table]
    struct.pack_into('<H', head, pe + 6, 3)
    struct.pack_into('<I', head, pe + 24 + 56, third_at + 0x10000)
    for n in range(16):
        struct.pack_into('<II', head, directories + 8 * n, 0, 0)
    struct.pack_into('<II', head, directories + 8, third_at, 20)
    if has_exports:
        struct.pack_into('<II', head, directories, exports_at, directory(0)[1])
    if has_resources:
        struct.pack_into('<II', head, directories + 16, resources_at, third_at + len(third) - resources_at)
    info = struct.pack('<4B5I3B', 13, 36 if wide else 9, method, 9, zlib.adler32(body), zlib.adler32(packed), len(body), len(packed), len(data), kind, mark if kind >= 0x24 else 0, 0)
    second_place = 0x400
    raw = b'UPX!' + info + bytes([sum(info) % 251])
    second = packed + bytes(-len(packed) % 512)
    for name, virtual, start, length, place in ((b'UPX0', size - first, first, 0, second_place), (b'UPX1', len(second), size, len(second), second_place),
                                                (b'UPX2', len(third), third_at, len(third), second_place + len(second))):
        head += struct.pack('<8sIIIIIIHHI', name, virtual, start, length, place, 0, 0, 0, 0, 0xe0000040)
    head = bytes(head) + bytes(second_place - len(raw) - len(head)) + raw
    return head + second + bytes(third)


if __name__ == '__main__':
    for path in sys.argv[1:]:
        with open(path, 'rb') as f:
            before = f.read()
        with open(path, 'wb') as f:
            f.write(pack(before, kind=0x13))
