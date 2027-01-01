"""The last step of some installers: a file and a difference beside it (HDiffPatch's HDIFF13, by sisong) become the file that the game needs.

A repack keeps the sounds of a game small that way: `inner.fgpack` holds them as Ogg, `inner.fgpack.x5` what turns that back into the
bytes of the game, which are an archive once more. The format was read from such files: after the mark and the compression's name stand
eleven numbers, then the covers (what is copied from the old file, and how much new lies before each), then a run-length list of what is
added to each byte of the result, then the new bytes. Everything in it is checked against the sizes, as the file is not to be trusted."""
import mmap, os

MARK = b'HDIFF13&'
MOST = 4 << 30      # of one file


class PatchError(Exception):
    pass


class Numbers:
    """Whole numbers in groups of seven bits, the highest first. The first byte may begin with a few other bits."""
    def __init__(self, data, at, end):
        self.data, self.at, self.end = data, at, end

    def next(self, other=0):
        """(the other bits, the number)"""
        first = self._byte()
        more, value = first & (0x80 >> other), first & ((0x80 >> other) - 1)
        while more:
            byte = self._byte()
            value, more = value << 7 | byte & 127, byte & 128
            if value >> 63:
                raise PatchError('a number in it is too large')
        return first >> (8 - other), value

    def _byte(self):
        if self.at >= self.end:
            raise PatchError('it ends too early')
        self.at += 1
        return self.data[self.at - 1]


def header(data):
    """(the eleven numbers, where the covers begin), or None when this is no such file or one that is compressed in itself."""
    if data[:len(MARK)] != MARK or data[len(MARK):len(MARK) + 1] != b'\0':
        return None
    numbers = Numbers(data, len(MARK) + 1, min(len(data), 200))
    try:
        sizes = [numbers.next()[1] for _ in range(11)]
    except PatchError:
        return None
    return None if any(sizes[i] for i in (4, 6, 8, 10)) else (sizes, numbers.at)      # a packed size of 0 says: as it is


def pairs(folder):
    """[(the old file, its difference, the size of the result)], by what the files say and not by their names alone."""
    out = []
    for at, _, names in os.walk(folder):
        for name in sorted(names):
            path = os.path.join(at, name)
            old = os.path.splitext(path)[0]
            if old != path and os.path.isfile(old) and os.path.isfile(path):
                with open(path, 'rb') as f:
                    told = header(f.read(200))
                if told and told[0][1] == os.path.getsize(old):
                    out.append((old, path, told[0][0]))
    return out


def _added(codes, numbers):
    """What is added to the bytes of the result: (how many bytes, one value for all of them or a piece with one for each)."""
    at = 0
    while numbers.at < numbers.end:
        kind, size = numbers.next(2)
        size += 1
        if kind < 2:
            yield size, b'\0\xff'[kind]
        else:
            take = 1 if kind == 2 else size
            if at + take > len(codes):
                raise PatchError('its list of changes ends too early')
            yield size, codes[at] if kind == 2 else codes[at:at + size]
            at += take


def _changed(pieces, added):
    """The pieces with the list added. Nearly all of it is 0 as a rule, and then a piece goes through as it is."""
    left, what, used = 0, 0, 0
    for piece in pieces:
        done = 0
        while done < len(piece):
            if not left:
                left, what = next(added, (0, 0))
                used = 0
                if not left:
                    raise PatchError('its list of changes is too short')
            size = min(left, len(piece) - done, 1 << 20)
            part = piece[done:done + size]
            if what != 0:
                add = what[used:used + size] if isinstance(what, bytes) else None
                part = bytes((a + b) & 255 for a, b in zip(part, add)) if add is not None else part.translate(bytes((n + what) & 255 for n in range(256)))
            yield part
            done, left, used = done + size, left - size, used + size


def _pieces(old, diff, at, covers, count, size, back=0):
    """The result without the changes: new bytes, which begin at `at` in the difference, and what is copied from the old file, in turn."""
    total = 0
    for _ in range(count):
        minus, step = covers.next(1)
        fresh, copied = covers.next()[1], covers.next()[1]
        start = back - step if minus else back + step
        total += fresh + copied
        if start < 0 or start + copied > len(old) or at + fresh > len(diff) or total > size:
            raise PatchError('it points outside of the files')
        yield diff[at:at + fresh]
        yield old[start:start + copied]
        at, back = at + fresh, start + copied
    if total + len(diff) - at != size:
        raise PatchError('its sizes do not fit')
    yield diff[at:]


def apply(old_path, diff_path, to):
    """Write the result to `to`, in pieces, so that it takes little memory however large it is."""
    with open(old_path, 'rb') as a, open(diff_path, 'rb') as b:
        if not os.path.getsize(old_path) or not os.path.getsize(diff_path):
            raise PatchError('a file of the two is empty')
        with mmap.mmap(a.fileno(), 0, access=mmap.ACCESS_READ) as old, mmap.mmap(b.fileno(), 0, access=mmap.ACCESS_READ) as diff:
            told = header(diff[:200])
            if not told:
                raise PatchError('it is of a kind that Homeport does not read')
            (size, was, count, covers, _, control, _, codes, _, fresh, _), at = told
            if was != len(old) or size > MOST or at + covers + control + codes + fresh != len(diff):
                raise PatchError('its sizes do not fit')
            ends = [at + covers, at + covers + control, at + covers + control + codes]
            with open(to, 'wb', buffering=4 << 20) as f:
                written = 0
                added = _added(diff[ends[1]:ends[2]], Numbers(diff, ends[0], ends[1]))
                pieces = _pieces(old, diff, ends[2], Numbers(diff, at, ends[0]), count, size)
                for piece in _changed(pieces, added):
                    f.write(piece)
                    written += len(piece)
                if written != size:
                    raise PatchError('its sizes do not fit')
    return size
