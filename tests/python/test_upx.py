#!/usr/bin/env python3
"""convert/translate/upx.py: a program that was packed with UPX is the old one again, and one that was tampered with stays closed."""
import os, random, shutil, struct, subprocess, sys, tempfile, unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', '..', 'convert'), os.path.join(HERE, '..', '..', 'convert', 'translate')]
import pefile
import upx
from test_converter import RET, minimal_pe, mov_eax, text_functions
from upx_fixtures import LZMA, NRV2B, NRV2D, NRV2E, add_tables, compress, pack

ROOM = 0x1180       # nothing is there in a fixture's code


def meaning(data):
    """What a program is, without the places that only its linker cared for."""
    pe = pefile.PE(data=data)
    o = pe.OPTIONAL_HEADER

    def leaves(folder, path=()):
        for e in folder.entries:
            name = path + (str(e.name) if e.name else e.id,)
            if hasattr(e, 'directory'):
                yield from leaves(e.directory, name)
            else:
                d = e.data.struct
                yield name, d.OffsetToData, pe.get_data(d.OffsetToData, d.Size)
    image = pe.get_memory_mapped_image()
    return {
        'header': (o.ImageBase, o.AddressOfEntryPoint, o.SizeOfImage, o.Subsystem, pe.FILE_HEADER.Characteristics, [(d.VirtualAddress, d.Size) for d in o.DATA_DIRECTORY]),
        'sections': [(s.Name, s.VirtualAddress, s.Misc_VirtualSize, s.SizeOfRawData, s.PointerToRawData, s.Characteristics) for s in pe.sections],
        'code': image[o.BaseOfCode:ROOM],
        'imports': [(d.dll.lower(), [(i.name, i.ordinal, i.address) for i in d.imports]) for d in getattr(pe, 'DIRECTORY_ENTRY_IMPORT', [])],
        'exports': [(e.name, e.ordinal, e.forwarder or e.address) for e in pe.DIRECTORY_ENTRY_EXPORT.symbols] if hasattr(pe, 'DIRECTORY_ENTRY_EXPORT') else None,
        'relocations': [(e.rva, e.type, pe.get_dword_at_rva(e.rva)) for b in getattr(pe, 'DIRECTORY_ENTRY_BASERELOC', []) for e in b.entries if e.type],
        'resources': list(leaves(pe.DIRECTORY_ENTRY_RESOURCE)) if hasattr(pe, 'DIRECTORY_ENTRY_RESOURCE') else None,
    }


def program(dll=True, large=1):
    call = lambda to, at: b'\xe8' + struct.pack('<i', to - at - 5) + RET
    code = text_functions(mov_eax(7), call(0x1000, 0x1010), call(0x1010, 0x1020), b'\xe9' + struct.pack('<i', 0x1000 - 0x1035), b'\x68\0\x10\x40\0' + RET,
                          b'\x85\xc0\x0f\x84' + struct.pack('<i', 0x1000 - 0x1058) + RET)[:0x180] + bytes(0x80)
    data = minimal_pe(imports=[('KERNEL32.dll', ['Sleep', 'GetTickCount']), ('ws2_32.dll', [23, 'send'])], code=code, dll=dll,
                      exports=[('Seven', 1, 0x1000), ('Again', 2, 0x1010), (None, 4, 0x1020), ('Away', 5, 'KERNEL32.Beep')])
    return add_tables(data, {1: b'the first text', 2: b'the second text', 7: b'the third' * 30 * large}, [0x1041])


class Unpacking(unittest.TestCase):
    maxDiff = 4000

    def same(self, packed, before):
        after = meaning(upx.unpacked(packed))
        for part, was in meaning(before).items():
            self.assertEqual(after[part], was, part)

    def test_each_method_and_filter(self):
        before = program()
        for method in (NRV2B, NRV2D, NRV2E, LZMA):
            for kind in (0, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x24, 0x25, 0x26, 0x46, 0x49):
                for names in (0, ROOM):
                    with self.subTest(method=method, kind=hex(kind), names=names):
                        self.same(pack(before, method, kind, names=names), before)

    def test_what_nobody_packed_stays_as_it_is(self):
        before = program()
        self.assertIs(upx.unpacked(before), before)
        for data in (b'', b'MZ', b'PK\3\4' + bytes(100), b'MZ' + b'\xff' * 100, minimal_pe()[:0x90]):
            self.assertIs(upx.unpacked(data), data)

    def test_the_methods_take_back_any_bytes(self):
        rng = random.Random(1)
        words = [bytes(rng.randrange(256) for _ in range(rng.randrange(1, 40))) for _ in range(60)]
        for size in (0, 1, 5, 300, 9000):
            data = b''.join(rng.choice(words) for _ in range(size)) + bytes(size)
            for method in (NRV2B, NRV2D, NRV2E):
                self.assertEqual(upx.expand(compress(data, method), len(data), method), data)

    def test_what_lies_behind_the_program_stays(self):
        before = program()
        self.assertEqual(upx.unpacked(pack(before) + b'an archive of its own')[-21:], b'an archive of its own')

    def test_one_that_was_changed_stays_closed(self):
        packed = pack(program())
        at = packed.index(b'UPX!')

        def changed(place, *values):
            data = bytearray(packed)
            data[place:place + len(values)] = bytes(values)
            return bytes(data)
        for data in (changed(at, *b'ABC!'), changed(at + 16, 1), changed(at + 31, packed[at + 31] ^ 1), changed(at + 200, packed[at + 200] ^ 1),
                     packed.replace(b'UPX0', b'.txt').replace(b'UPX1', b'.dat'), packed[:at + 100]):
            with self.assertRaises(upx.Changed):
                upx.unpacked(data)

    def test_nonsense_never_gets_through_as_anything_else(self):
        """Damaged bytes behind good sums: an answer or a refusal, and no other end."""
        rng = random.Random(2)
        for _ in range(300):
            method = rng.choice((NRV2B, NRV2D, NRV2E))
            body = bytearray(compress(bytes(rng.randrange(4) for _ in range(500)), method))
            for _ in range(3):
                body[rng.randrange(len(body))] = rng.randrange(256)
            try:
                self.assertLessEqual(len(upx.expand(bytes(body), 500, method)), 500 + 500 * 8)
            except (upx.Refused, IndexError):
                pass

    def test_the_tool_itself(self):
        """What the real packer makes of the same program, where it is installed."""
        tool, before = shutil.which('upx'), program(dll=False, large=100)
        if not tool:
            self.skipTest('upx is not installed')
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, 'game.exe')
            for options in (['--nrv2b'], ['--nrv2d'], ['--nrv2e'], ['--lzma']):
                with open(path, 'wb') as f:
                    f.write(before)
                subprocess.run([tool, '-qqq', '--force', '--strip-relocs=0', *options, path], check=True, capture_output=True)
                with open(path, 'rb') as f:
                    self.same(f.read(), before)


if __name__ == '__main__':
    unittest.main()
