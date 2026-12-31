"""textures.py <folder>: writes textures.res, the resources that textures.cpp has D3DX read: pictures as raw data and as a bitmap, and shaders."""
import struct
import sys

RT_BITMAP, RT_RCDATA = 2, 10


def dds(width, height, faces, depth, dots):
    caps = 0xfe00 if faces == 6 else 0x200000 if depth else 0
    head = struct.pack('<4s7I44x8I5I', b'DDS ', 124, 0x100f | (0x800000 if depth else 0), height, width, width * 4, depth, 1,
                       32, 0x41, 0, 32, 0xff0000, 0xff00, 0xff, 0xff000000, 0x1000, caps, 0, 0, 0)
    assert len(head) == 128 and len(dots) == width * height * faces * max(depth, 1)
    return head + struct.pack(f'<{len(dots)}I', *dots)


def bitmap():       # as a resource: without the 14 bytes that a .bmp file begins with. Blue above, red below.
    return struct.pack('<IiiHHIIiiII', 40, 2, 2, 1, 24, 0, 16, 0, 0, 0, 0) + bytes([0, 0, 255] * 2 + [0, 0] + [255, 0, 0] * 2 + [0, 0])


SHADER = b'float4 tint; float4 main() : COLOR { return tint * SCALE; }\n'
ASSEMBLED = b'ps_2_0\nmov oC0, c0\n'
EFFECT = b'float4 vertex(float4 at : POSITION) : POSITION { return at; }\ntechnique only { pass p { VertexShader = compile vs_2_0 vertex(); } }\n'

RESOURCES = [
    (RT_RCDATA, 'PICTURE', dds(2, 2, 1, 0, [0xff112233, 0xff445566, 0xff778899, 0xffaabbcc])),
    (RT_BITMAP, 5, bitmap()),
    (RT_RCDATA, 7, dds(1, 1, 6, 0, [0xff000001 * (face + 1) & 0xffffffff | 0xff000000 for face in range(6)])),
    (RT_RCDATA, 8, dds(1, 1, 1, 2, [0xff0000aa, 0xff0000bb])),
    (RT_RCDATA, 'SHADER', SHADER), (RT_RCDATA, 'ASSEMBLED', ASSEMBLED), (RT_RCDATA, 'EFFECT', EFFECT),
]


def ident(name): return struct.pack('<HH', 0xffff, name) if isinstance(name, int) else name.encode('utf-16le') + b'\0\0'


def entry(kind, name, data):
    names = ident(kind) + ident(name)
    names += b'\0' * (-len(names) % 4)
    head = struct.pack('<II', len(data), len(names) + 24) + names + struct.pack('<IHHII', 0, 0x30, 0x409, 0, 0)
    return head + data + b'\0' * (-len(data) % 4)


with open(f'{sys.argv[1]}/textures.res', 'wb') as out:
    out.write(entry(0, 0, b''))
    for one in RESOURCES: out.write(entry(*one))
