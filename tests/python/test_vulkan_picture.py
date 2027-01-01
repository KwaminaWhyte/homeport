"""test_vulkan_picture.py <the converted Vulkan program>: what --shot writes of a Vulkan program's window has the program's colours."""
import os, struct, subprocess, sys, tempfile, zlib


def pixels(path):
    """Width and rows of bytes of a PNG with 8 bits a channel, and how many channels."""
    data, at, packed = open(path, 'rb').read(), 8, b''
    while at < len(data):
        size, kind = struct.unpack_from('>I4s', data, at)
        if kind == b'IHDR': width, height, _, colour = struct.unpack_from('>IIBB', data, at + 8)
        if kind == b'IDAT': packed += data[at + 8:at + 8 + size]
        at += size + 12
    step, raw = {2: 3, 6: 4}[colour], zlib.decompress(packed)
    rows, above = [], bytearray(width * step)
    for y in range(height):
        kind, row = raw[y * (width * step + 1)], bytearray(raw[y * (width * step + 1) + 1:(y + 1) * (width * step + 1)])
        for x in range(len(row)):
            left, up, corner = row[x - step] if x >= step else 0, above[x], above[x - step] if x >= step else 0
            near = min((left, up, corner), key=lambda one: abs(left + up - corner - one))
            row[x] = (row[x] + (0, left, up, (left + up) // 2, near)[kind]) & 255
        rows.append(row)
        above = row
    return width, rows, step


with tempfile.TemporaryDirectory() as home:
    os.makedirs(f'{home}/Library/Application Support')
    shot = f'{home}/shot.png'
    run = subprocess.run([sys.argv[1], '--clock', 'virtual', '--shot', f'100:{shot}'], capture_output=True, text=True, timeout=50,
                         env={**os.environ, 'HOME': home, 'SDL_VIDEO_DRIVER': 'dummy', 'SDL_AUDIO_DRIVER': 'dummy'})
    if run.returncode or not os.path.exists(shot): sys.exit(f'exit {run.returncode}, no picture\n{run.stderr[-2000:]}')
    width, rows, step = pixels(shot)
    at = lambda x, y: tuple(rows[y][x * step:x * step + 3])
    seen = (width, at(2, 2), at(width - 3, 2), at(2, len(rows) - 3))
    if seen != (492, (255, 102, 0), (0, 0, 255), (0, 0, 255)): sys.exit(f'a wrong picture: {seen}')
