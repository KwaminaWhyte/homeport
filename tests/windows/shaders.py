"""Writes shaders.h: the few compiled shaders the Direct3D 10 and 11 tests need, assembled here from Microsoft's documented
token format, so no Microsoft compiler is needed. shaders.py out.h"""
import math, struct, sys


def checksum(data):
    """MD5 with the last block laid out in the way these files want it."""
    shifts = [7, 12, 17, 22] * 4 + [5, 9, 14, 20] * 4 + [4, 11, 16, 23] * 4 + [6, 10, 15, 21] * 4
    table = [int(abs(math.sin(i + 1)) * 2 ** 32) & 0xffffffff for i in range(64)]
    bits, tail = len(data) * 8, data[len(data) & ~63:]
    first, last = struct.pack('<I', bits & 0xffffffff), struct.pack('<I', bits >> 2 | 1)
    if len(tail) >= 56:
        tail = (tail + b'\x80').ljust(64, b'\0') + (first + bytes(56) + last)
    else:
        tail = first + (tail + b'\x80').ljust(56, b'\0') + last
    whole = data[:len(data) & ~63] + tail
    state = [0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476]
    for at in range(0, len(whole), 64):
        words = struct.unpack_from('<16I', whole, at)
        a, b, c, d = state
        for i in range(64):
            if i < 16: f, g = b & c | ~b & d, i
            elif i < 32: f, g = d & b | ~d & c, (5 * i + 1) % 16
            elif i < 48: f, g = b ^ c ^ d, (3 * i + 5) % 16
            else: f, g = c ^ (b | ~d & 0xffffffff), 7 * i % 16
            f = (f + a + table[i] + words[g]) & 0xffffffff
            a, d, c, b = d, c, b, (b + (f << shifts[i] | f >> 32 - shifts[i])) & 0xffffffff
        state = [(x + y) & 0xffffffff for x, y in zip(state, (a, b, c, d))]
    return struct.pack('<4I', *state)


def signature(*elements):
    """Each is (name, system value, register)."""
    names, out = b'', struct.pack('<2I', len(elements), 8)
    for name, system, register in elements:
        out += struct.pack('<5I4B', 8 + 24 * len(elements) + len(names), 0, system, 3, register, 15, 15, 0, 0)
        names += name.encode() + b'\0'
    return out + names + bytes(-len(names) % 4)


def container(*chunks):
    body, offsets, at = b'', [], 32 + 4 * len(chunks)
    for name, data in chunks:
        offsets.append(at + len(body))
        body += name + struct.pack('<I', len(data)) + data
    rest = struct.pack(f'<{3 + len(chunks)}I', 1, at + len(body), len(chunks), *offsets) + body
    return b'DXBC' + checksum(rest) + rest


def shader(kind, inputs, outputs, *instructions, model=0x50, more=()):
    code = [word for i in instructions for word in (i[0] | len(i) << 24, *i[1:])]
    program = struct.pack(f'<{len(code) + 2}I', kind << 16 | model, len(code) + 2, *code)
    return container(*more, (b'ISGN', signature(*inputs)), (b'OSGN', signature(*outputs)), (b'SHDR' if model < 0x50 else b'SHEX', program))


def constants(buffer, variable):
    """The description of a pixel shader's one constant buffer, which has one float4."""
    names = b'made here\0' + buffer.encode() + b'\0' + variable.encode() + b'\0'
    names += bytes(-len(names) % 4)
    binding, block, value, kind, text = 28, 60, 84, 108, 124
    buffer_name = text + len(b'made here\0')
    out = struct.pack('<7I', 1, block, 1, binding, 0xffff0400, 0x100, text)
    out += struct.pack('<8I', buffer_name, 0, 0, 0, 0, 0, 1, 0)
    out += struct.pack('<6I', buffer_name, 1, value, 16, 0, 0)
    out += struct.pack('<6I', buffer_name + len(buffer) + 1, 0, 16, 2, kind, 0)
    out += struct.pack('<6HI', 1, 3, 1, 4, 0, 0, 0)
    return b'RDEF', out + names


MOV, RET, EMIT = 54, (62,), 117
INPUT, OUTPUT, INPUT_ALL = 0x001010f2, 0x001020f2, 0x00101e46  # v0.xyzw and o0.xyzw as places, v0.xyzw as a value
position = ('SV_Position', 1, 0)
SHADERS = {
    # o0 = v0
    'vertex_shader': shader(1, [('POSITION', 0, 0)], [position], (95, INPUT, 0), (103, OUTPUT, 0, 1), (MOV, OUTPUT, 0, INPUT_ALL, 0), RET),
    # o0 = cb0[0]
    'pixel_shader': shader(0, [position], [('SV_Target', 0, 0)], (89, 0x00208e46, 0, 1), (101, OUTPUT, 0), (MOV, OUTPUT, 0, 0x00208e46, 0, 0), RET),
    # u0[id].value = id * 3, four at a time
    'compute_shader': shader(5, [], [], (158, 0x0011e000, 0, 4), (95, 0x00020012), (104, 1), (155, 4, 1, 1),
                             (38, 0x0000d000, 0x00100012, 0, 0x0002000a, 0x00004001, 3),
                             (168, 0x0011e012, 0, 0x0002000a, 0x00004001, 0, 0x0010000a, 0), RET),
    # one point in, the same point out
    'geometry_shader': shader(2, [position], [position], (93 | 1 << 11, ), (97, 0x002010f2, 1, 0, 1), (143, 0x00110000, 0), (92 | 1 << 11, ),
                              (103, OUTPUT, 0, 1), (94, 1), (MOV, OUTPUT, 0, 0x00201e46, 0, 0), (EMIT, 0x00110000, 0), RET),
    # The first two and the last again for shader model 4, which is all that Direct3D 10 knows.
    'vertex_shader_4': shader(1, [('POSITION', 0, 0)], [position], (95, INPUT, 0), (103, OUTPUT, 0, 1), (MOV, OUTPUT, 0, INPUT_ALL, 0), RET, model=0x40),
    'pixel_shader_4': shader(0, [position], [('SV_Target', 0, 0)], (89, 0x00208e46, 0, 1), (101, OUTPUT, 0), (MOV, OUTPUT, 0, 0x00208e46, 0, 0), RET,
                             model=0x40, more=[constants('Paint', 'colour')]),
    'geometry_shader_4': shader(2, [position], [position], (97, 0x002010f2, 1, 0, 1), (93 | 1 << 11, ), (92 | 1 << 11, ),
                                (103, OUTPUT, 0, 1), (94, 1), (MOV, OUTPUT, 0, 0x00201e46, 0, 0), (19, ), RET, model=0x40),
    # r0.xy = v0.xy / 32; o0 = t0.Sample(s0, r0.xy)
    'texture_shader_4': shader(0, [position], [('SV_Target', 0, 0)], (90, 0x00106000, 0), (88 | 3 << 11, 0x00107000, 0, 0x5555),
                               (100 | 4 << 11, 0x00101032, 0, 1), (101, OUTPUT, 0), (104, 1),
                               (56, 0x00100032, 0, 0x00101046, 0, 0x00004002, 0x3d000000, 0x3d000000, 0, 0),
                               (69, OUTPUT, 0, 0x00100046, 0, 0x00107e46, 0, 0x00106000, 0), RET, model=0x40),
    # What D3D10GetInputSignatureBlob has to make of vertex_shader_4.
    'vertex_signature': container((b'ISGN', signature(('POSITION', 0, 0)))),
}

with open(sys.argv[1], 'w') as f:
    f.write('// Made by tests/windows/shaders.py.\n')
    for name, data in SHADERS.items():
        f.write(f'static const unsigned char {name}[] = {{{",".join(map(str, data))}}};\n')
