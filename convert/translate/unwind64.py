"""What a 64-bit program's `.xdata` says about a function: the function that a part belongs to, and the places in the code that
only exceptions reach. Filters, catch blocks and destructors are functions of their own. Where a handler carries on in the
middle of its function, the converted program needs a way in too."""
import struct
from collections import namedtuple

HANDLER, UNWIND_HANDLER, CHAINED = 1, 2, 4
Parts = namedtuple('Parts', 'parent handler data')
CPP_MAGIC = {0x19930520, 0x19930521, 0x19930522}


def number(image, at, kind='<I'):
    return struct.unpack_from(kind, image, at)[0] if 0 <= at <= len(image) - struct.calcsize(kind) else 0


def unwind_parts(image, unwind):
    """parent: the function that this .pdata entry continues, or None. handler and data: who is asked about exceptions, and its tables."""
    if unwind & 1:  # it points to another entry of .pdata, whose unwinding it shares
        return Parts(number(image, unwind & ~1), 0, 0)
    if not 0 < unwind <= len(image) - 4:
        return Parts(None, 0, 0)
    flags, codes = image[unwind] >> 3, image[unwind + 2]
    after = unwind + 4 + (codes + 1 & ~1) * 2
    if flags & CHAINED:
        return Parts(number(image, after), 0, 0)
    if flags & (HANDLER | UNWIND_HANDLER):
        return Parts(None, number(image, after), after + 4)
    return Parts(None, 0, 0)


class Bytes:
    """Reads bytes and the packed numbers of the Itanium C++ ABI: seven bits a byte, the lowest first."""

    def __init__(self, image, at):
        self.image, self.at = image, at

    def byte(self):
        self.at += 1
        return self.image[self.at - 1] if self.at <= len(self.image) else 0

    def number(self):
        value = shift = 0
        while (one := self.byte()) & 0x80 and shift < 56:
            value |= (one & 0x7f) << shift
            shift += 7
        return value | (one & 0x7f) << shift


class Packed(Bytes):
    """Reads the packed numbers of the newer C++ tables: the low bits of the first byte tell how many bytes there are."""

    def packed(self):
        first = self.image[self.at] if self.at < len(self.image) else 0
        for bits, mask, wanted in ((1, 1, 0), (2, 3, 1), (3, 7, 3), (4, 15, 7)):
            if first & mask == wanted:
                value = int.from_bytes(self.image[self.at:self.at + bits], 'little') >> bits
                self.at += bits
                return value
        self.at += 5
        return number(self.image, self.at - 4)

    def rva(self):
        self.at += 4
        return number(self.image, self.at - 4)


def scope_places(p, begin, data):
    """The table of __C_specific_handler: a count, then first, end, filter and target of each __try. None when it is not one."""
    count = number(p.image, data)
    if not 0 < count < 4096 or data + 4 + count * 16 > len(p.image):
        return None
    places, landings, ours = set(), set(), p.owner(begin)
    for i in range(count):
        first, end, chosen, target = struct.unpack_from('<4I', p.image, data + 4 + i * 16)
        if not first < end + 1 or p.owner(first) != ours or chosen > 1 and not p.is_code(chosen) or target and not p.is_code(target):
            return None
        if chosen > 1: places.add(chosen)
        if target: landings.add(target)
    return places, landings


def landing_places(p, begin, data):
    """The table of __gxx_personality_seh0, of GCC and Clang for Windows, in the format of the Itanium C++ ABI: where each call that may
    throw carries on, to clean up or to catch. None when it is not one."""
    end = (p.range_at(begin) or (0, 0))[1]
    r = Bytes(p.image, data)
    if r.byte() != 0xff: return None    # the landing places count from the function's start
    if r.byte() != 0xff: r.number()     # how far it is to the types that are caught
    if r.byte() != 1: return None       # the numbers are packed
    size = r.number()
    last, landings, before = r.at + size, set(), 0
    if not 0 < size < 1 << 20 or last > len(p.image): return None
    while r.at < last:
        start, length, landing, _ = r.number(), r.number(), r.number(), r.number()
        if start < before or begin + start + length > end or begin + landing >= end: return None
        before = start + length
        if landing: landings.add(begin + landing)
    return landings if r.at == last else None


def cpp_places(p, info):
    """The tables of __CxxFrameHandler3: destructors to run and catch blocks. Where a catch block carries on is in its own code."""
    states, steps, tries, blocks = (number(p.image, info + i) for i in (4, 8, 12, 16))
    places = set()
    if max(states, tries) > 1 << 16: return places
    for i in range(states if steps else 0):
        places.add(number(p.image, steps + i * 8 + 4))
    for i in range(tries if blocks else 0):
        catches, catch = number(p.image, blocks + i * 20 + 12), number(p.image, blocks + i * 20 + 16)
        for k in range(min(catches, 256)):
            places.add(number(p.image, catch + k * 20 + 12))
    return places


def packed_places(p, begin, info):
    """The same of __CxxFrameHandler4, which packs its tables. These do say where a catch block carries on."""
    places, landings, r = set(), set(), Packed(p.image, info)
    header = r.byte()
    if header & 4: r.packed()
    steps, blocks = r.rva() if header & 8 else 0, r.rva() if header & 16 else 0
    if steps:
        r = Packed(p.image, steps)
        for _ in range(min(r.packed(), 1 << 16)):
            kind = r.packed() & 3
            if kind: places.add(r.rva())
            if kind in (1, 2): r.packed()
    if blocks:
        r = Packed(p.image, blocks)
        for _ in range(min(r.packed(), 1 << 16)):
            r.packed(), r.packed(), r.packed()
            h = Packed(p.image, r.rva())
            for _ in range(min(h.packed(), 256)):
                has = h.byte()
                if has & 1: h.packed()
                if has & 2: h.rva()
                if has & 4: h.packed()
                places.add(h.rva())
                for _ in range(has >> 4 & 3):
                    landings.add(h.rva() if has & 8 else begin + h.packed())
    return places, landings


def thrown_places(p, at):
    """The functions that a ThrowInfo names, which is what `throw` says about its object, or nothing when this is not one."""
    flags, destroy, compatible, types = (number(p.image, at + i) for i in (0, 4, 8, 12))
    count = number(p.image, types) if types and flags < 32 else 0
    if not 0 < count < 256 or any(v and not p.is_code(v) for v in (destroy, compatible)):
        return ()
    places = {destroy, compatible}
    for i in range(count):
        one = number(p.image, types + 4 + i * 4)
        kind, name, copy = number(p.image, one), number(p.image, one + 4), number(p.image, one + 24)
        if not one or kind > 31 or p.image[name + 16:name + 17] != b'.' or copy and not p.is_code(copy):
            return ()
        places.add(copy)
    return tuple(places - {0})


def code_places(p, begin, parts):
    """(functions, landings) that the exception tables of a function name. Which handler reads them is not known here, so what
    does not look like the tables of one is passed over."""
    if not parts.handler:
        return set(), set()
    places, landings = {parts.handler}, set()
    if found := scope_places(p, begin, parts.data):
        places |= found[0]
        landings |= found[1]
    elif found := landing_places(p, begin, parts.data):
        landings |= found
    else:
        info = number(p.image, parts.data)
        if 0 < info < len(p.image) - 40:
            if number(p.image, info) & 0x1fffffff in CPP_MAGIC:
                places |= cpp_places(p, info)
            elif not p.image[info] & 0x82 and not p.is_code(info):
                more = packed_places(p, begin, info)
                if all(p.is_code(v) for v in more[0] | more[1]):
                    places |= more[0]
                    landings |= more[1]
    return {v for v in places if p.is_code(v)}, {v for v in landings if p.is_code(v)}
