"""x_files.py <folder>: writes the .x files that x_files.cpp reads, all with the same objects: as text, binary with floats of 32 and of 64 bits,
and both of them packed. They go into x_files.h, and one into x_files.res as a resource. The format is the one in Microsoft's "DirectX File Format"."""
import struct
import sys
import uuid
import zlib

POINT, BOX, LONG = (uuid.UUID(f'0f1e2d3c-4b5a-6978-8796-a5b4c3d2e1f{n}') for n in range(3))
FIRST = uuid.UUID('11223344-5566-7788-99aa-bbccddeeff00')
COUNT = 20000       # numbers in the long object: more than one packed block has room for

TEMPLATES = f'''xof 0302txt 0064
// a comment
template Point {{ <{POINT}> FLOAT x; FLOAT y; DOUBLE z; }}
template Box {{
 <{BOX}>
 WORD kind; # another comment
 Point corner;
 STRING picture;
 DWORD count;
 array Point points[count];
 array UCHAR grid[2][3];
 [...]
}}
template Long {{ <{LONG}> DWORD count; array DWORD numbers[count]; [Point <{POINT}>] }}
'''


def numbers(n):
    return (n * n) & 0xffff


def text():
    many = ','.join(str(numbers(n)) for n in range(COUNT))
    return f'''xof 0303txt 0032
Box first {{
 <{FIRST}>
 7; 1.5;-2.25;1e3;; "models\\wall.png"; 2;
 1;2;3;, .5;-0.5;+4.0;;
 1,2,3,4,5,255;
 Point 01_inside {{ 9.0;8.0;7.0; }}
 {{ second }}
 {{ <{FIRST}> }}
 {{ nowhere }}
}}
BOX second{{65535;0;0;0;;"";0;0,0,0,0,0,0;}} // names of templates in any case
Long {{ {COUNT}; {many}; }}
'''.encode()


class Binary:
    def __init__(self, wide):
        self.out, self.wide = b'xof 0303bin ' + (b'0064' if wide else b'0032'), wide

    def token(self, *codes): self.out += struct.pack(f'<{len(codes)}H', *codes)
    def name(self, text): self.token(1); self.out += struct.pack('<I', len(text)) + text.encode()
    def string(self, text): self.token(2); self.out += struct.pack('<I', len(text)) + text.encode(); self.token(20)
    def guid(self, guid): self.token(5); self.out += guid.bytes_le
    def integers(self, *values): self.token(6); self.out += struct.pack(f'<I{len(values)}I', len(values), *values)
    def floats(self, *values): self.token(7); self.out += struct.pack(f'<I{len(values)}{"d" if self.wide else "f"}', len(values), *values)
    def number(self, value): self.token(3); self.out += struct.pack('<I', value)


OPEN, CLOSE, OPEN_BRACKET, CLOSE_BRACKET, DOT, SEMICOLON, TEMPLATE, WORD, DWORD, FLOAT, DOUBLE, UCHAR, STRING, ARRAY = 10, 11, 14, 15, 18, 20, 31, 40, 41, 42, 43, 45, 49, 52


def binary_templates():
    b = Binary(True)

    def member(kind, name):
        b.name(kind) if isinstance(kind, str) else b.token(kind)
        b.name(name)
        b.token(SEMICOLON)

    def array(kind, name, *sizes):
        b.token(ARRAY)
        b.name(kind) if isinstance(kind, str) else b.token(kind)
        b.name(name)
        for size in sizes:
            b.token(OPEN_BRACKET)
            b.name(size) if isinstance(size, str) else b.number(size)
            b.token(CLOSE_BRACKET)
        b.token(SEMICOLON)

    def begin(name, guid): b.token(TEMPLATE); b.name(name); b.token(OPEN); b.guid(guid)

    begin('Point', POINT); member(FLOAT, 'x'); member(FLOAT, 'y'); member(DOUBLE, 'z'); b.token(CLOSE)
    begin('Box', BOX); member(WORD, 'kind'); member('Point', 'corner'); member(STRING, 'picture'); member(DWORD, 'count')
    array('Point', 'points', 'count'); array(UCHAR, 'grid', 2, 3); b.token(OPEN_BRACKET, DOT, DOT, DOT, CLOSE_BRACKET, CLOSE)
    begin('Long', LONG); member(DWORD, 'count'); array(DWORD, 'numbers', 'count'); b.token(OPEN_BRACKET); b.name('Point'); b.guid(POINT); b.token(CLOSE_BRACKET, CLOSE)
    return b.out


def binary(wide):
    b = Binary(wide)
    b.name('Box'); b.name('first'); b.token(OPEN); b.guid(FIRST)
    b.integers(7); b.floats(1.5, -2.25, 1000); b.string('models\\wall.png'); b.number(2); b.floats(1, 2, 3, .5, -.5, 4); b.integers(1, 2, 3, 4, 5, 255)
    b.name('Point'); b.name('01_inside'); b.token(OPEN); b.floats(9, 8, 7); b.token(CLOSE)
    b.token(OPEN); b.name('second'); b.token(CLOSE, OPEN); b.guid(FIRST); b.token(CLOSE, OPEN); b.name('nowhere'); b.token(CLOSE, CLOSE)
    b.name('BOX'); b.name('second'); b.token(OPEN); b.integers(65535); b.floats(0, 0, 0); b.string(''); b.integers(0, 0, 0, 0, 0, 0, 0); b.token(CLOSE)
    b.name('Long'); b.token(OPEN); b.integers(COUNT, *map(numbers, range(COUNT))); b.token(CLOSE)
    return b.out


def packed(data):
    out, before = data[:8] + {b'txt ': b'tzip', b'bin ': b'bzip'}[data[8:12]] + data[12:16] + struct.pack('<I', len(data)), b''
    for at in range(16, len(data), 32768):
        block = data[at:at + 32768]
        squeeze = zlib.compressobj(9, zlib.DEFLATED, -15, 9, zlib.Z_DEFAULT_STRATEGY, before) if before else zlib.compressobj(9, zlib.DEFLATED, -15)
        small = b'CK' + squeeze.compress(block) + squeeze.flush()
        out += struct.pack('<HH', len(block), len(small)) + small
        before = block
    return out


def resource(kind, name, data):     # a .res file: an empty entry, then this one, both named with numbers or in capitals
    def text(name): return struct.pack('<HH', 0xffff, name) if isinstance(name, int) else (name + '\0').encode('utf-16-le')

    def entry(kind, name, data):
        names = text(kind) + text(name)
        names += bytes(-len(names) % 4)
        return struct.pack('<II', len(data), 24 + len(names)) + names + bytes(16) + data + bytes(-len(data) % 4)
    return entry(0, 0, b'') + entry(kind, name, data)


if __name__ == '__main__':
    files = {'templates_text': TEMPLATES.encode(), 'templates_binary': binary_templates(), 'file_text': text(), 'file_binary': binary(False), 'file_wide': binary(True)}
    files['file_text_packed'], files['file_binary_packed'] = packed(files['file_text']), packed(files['file_binary'])
    with open(f'{sys.argv[1]}/x_files.h', 'w') as header:
        header.write(f'enum {{ LONG_COUNT = {COUNT} }};\n')
        for name, data in files.items(): header.write(f'static const unsigned char {name}[] = {{{",".join(map(str, data))}}};\n')
    with open(f'{sys.argv[1]}/x_files.res', 'wb') as res: res.write(resource('MESH', 5, files['file_binary_packed']))
