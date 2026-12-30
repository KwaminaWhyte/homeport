#!/usr/bin/env python3
"""Headless checks for converter format/library rejection and survey.py findings."""
import contextlib
import glob
import io
import os
import re
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert', 'translate')]
import bridge_lists
import convert
import survey
from xaudio2_headers import xaudio2_headers


def align(value, alignment):
    return (value + alignment - 1) & ~(alignment - 1)


def minimal_pe(imports=(), section_names=('.text', '.rdata'), machine=0x14c, magic=0x10b, dotnet=False,
               dll=False, imagebase=0x400000, exports=(), tls=None, code=None, delay_imports=()):
    """Build a small PE32 (or header-only PE64) with imports, exports, TLS and enough code for pefile and Program.

    imports/delay_imports: (library, [name or ordinal int]) entries.
    exports: (name or None, ordinal or None, target RVA or forwarder string) entries.
    tls: dict(data=bytes, zeros=int, callbacks=[RVA...]) makes a TLS directory."""
    imports = list(imports)
    exports = list(exports)
    delay_imports = list(delay_imports)
    pe32 = magic == 0x10b
    optional_size = 0xE0 if pe32 else 0xF0
    at = 0x80
    optional = at + 0x18
    table = optional + optional_size
    headers = align(table + 40 * max(2, len(section_names)), 0x200)
    text = code if code is not None else (b'\xc3' + b'\xcc' * 0x1ff)
    rdata = bytearray(max(0x4000, 32 * len(exports)))
    pos = 20 * (len(imports) + 1)
    rva_base = 0x2000
    rva = lambda off: rva_base + off
    entries = []
    for library, names in imports:
        pos = align(pos, 4)
        ilt = pos
        pos += 4 * (len(names) + 1)
        pos = align(pos, 4)
        iat = pos
        pos += 4 * (len(names) + 1)
        library_off = pos
        encoded_library = library.encode('latin-1') + b'\0'
        rdata[pos:pos + len(encoded_library)] = encoded_library
        pos += len(encoded_library)
        hint_names = []
        for name in names:
            if isinstance(name, int):
                hint_names.append(('ordinal', name))
                continue
            pos = align(pos, 2)
            hint_names.append(pos)
            encoded_name = name.encode('latin-1') + b'\0'
            rdata[pos] = 0
            rdata[pos + 1] = 0
            pos += 2
            rdata[pos:pos + len(encoded_name)] = encoded_name
            pos += len(encoded_name)
        entries.append((library_off, ilt, iat, hint_names))
    for index, (library_off, ilt, iat, hint_names) in enumerate(entries):
        struct.pack_into('<IIIII', rdata, index * 20, rva(ilt), 0, 0, rva(library_off), rva(iat))
        for item, hint in enumerate(hint_names):
            value = (0x80000000 | hint[1]) if isinstance(hint, tuple) else rva(hint)
            struct.pack_into('<I', rdata, ilt + item * 4, value)
            struct.pack_into('<I', rdata, iat + item * 4, value)

    delay_dir_rva = delay_dir_size = 0
    if delay_imports:
        pos = align(pos, 4)
        delay_table = pos
        pos += 32 * (len(delay_imports) + 1)
        delay_entries = []
        for library, names in delay_imports:
            pos = align(pos, 4)
            ilt = pos
            pos += 4 * (len(names) + 1)
            pos = align(pos, 4)
            iat = pos
            pos += 4 * (len(names) + 1)
            library_off = pos
            encoded_library = library.encode('latin-1') + b'\0'
            rdata[pos:pos + len(encoded_library)] = encoded_library
            pos += len(encoded_library)
            hint_names = []
            for name in names:
                if isinstance(name, int):
                    hint_names.append(('ordinal', name))
                    continue
                pos = align(pos, 2)
                hint_names.append(pos)
                encoded_name = name.encode('latin-1') + b'\0'
                rdata[pos] = 0
                rdata[pos + 1] = 0
                pos += 2
                rdata[pos:pos + len(encoded_name)] = encoded_name
                pos += len(encoded_name)
            delay_entries.append((library_off, ilt, iat, hint_names))
        for index, (library_off, ilt, iat, hint_names) in enumerate(delay_entries):
            struct.pack_into('<IIIIIIII', rdata, delay_table + index * 32, 1, rva(library_off), 0, rva(iat), rva(ilt), 0, 0, 0)
            for item, hint in enumerate(hint_names):
                value = (0x80000000 | hint[1]) if isinstance(hint, tuple) else rva(hint)
                struct.pack_into('<I', rdata, ilt + item * 4, value)
                struct.pack_into('<I', rdata, iat + item * 4, value)
        delay_dir_rva = rva(delay_table)
        delay_dir_size = 32 * (len(delay_entries) + 1)

    export_off = export_size = 0
    if exports:
        pos = align(pos, 4)
        export_off = pos
        base_ord = min([item[1] for item in exports if item[1] is not None], default=1)
        used = {item[1] for item in exports if item[1] is not None}
        next_ord = base_ord
        normalized = []
        for name, ordinal, target in exports:
            if ordinal is None:
                while next_ord in used:
                    next_ord += 1
                ordinal = next_ord
                used.add(ordinal)
                next_ord += 1
            normalized.append((name, ordinal, target))
        count_functions = max(item[1] for item in normalized) - base_ord + 1
        named = sorted((item for item in normalized if item[0] is not None), key=lambda item: item[0].encode('latin-1'))
        eat = pos + 40
        names_at = eat + 4 * count_functions
        ords_at = names_at + 4 * len(named)
        cursor = align(ords_at + 2 * len(named), 4)

        def add_string(value):
            nonlocal cursor
            encoded = value.encode('latin-1') + b'\0'
            here = cursor
            rdata[here:here + len(encoded)] = encoded
            cursor += len(encoded)
            return here

        dll_name = add_string('fixture.dll')
        for name, ordinal, target in normalized:
            target_rva = rva(add_string(target)) if isinstance(target, str) else target
            struct.pack_into('<I', rdata, eat + 4 * (ordinal - base_ord), target_rva)
        for index, (name, ordinal, target) in enumerate(named):
            struct.pack_into('<I', rdata, names_at + 4 * index, rva(add_string(name)))
            struct.pack_into('<H', rdata, ords_at + 2 * index, ordinal - base_ord)
        struct.pack_into('<IIHHIIIIIII', rdata, export_off, 0, 0, 0, 0, rva(dll_name), base_ord,
                         count_functions, len(named), rva(eat), rva(names_at), rva(ords_at))
        export_size = cursor - export_off
        pos = cursor

    tls_off = tls_size = 0
    if tls:
        raw = tls.get('data', b'\x11\x22\x33\x44')
        zeros = tls.get('zeros', 0)
        callbacks = list(tls.get('callbacks', []))
        pos = align(pos, 4)
        raw_off = pos
        rdata[raw_off:raw_off + len(raw)] = raw
        pos += len(raw)
        pos = align(pos, 4)
        index_off = pos
        pos += 4
        callbacks_off = align(pos, 4)
        pos = callbacks_off
        for callback in callbacks:
            struct.pack_into('<I', rdata, pos, imagebase + callback)
            pos += 4
        struct.pack_into('<I', rdata, pos, 0)
        pos += 4
        tls_off = align(pos, 4)
        pos = tls_off
        start = imagebase + rva(raw_off) if raw else 0
        end = start + len(raw) if raw else 0
        struct.pack_into('<IIIIII', rdata, tls_off, start, end, imagebase + rva(index_off),
                         imagebase + rva(callbacks_off), zeros, 0)
        pos += 24
        tls_size = 24

    raw_rdata_size = align(max(0x200, pos), 0x200)
    rdata_bytes = bytes(rdata[:raw_rdata_size])
    size_of_image = 0x2000 + align(max(raw_rdata_size, 0x200), 0x1000)
    image = bytearray(headers)
    image[0:2] = b'MZ'
    struct.pack_into('<I', image, 0x3c, at)
    image[at:at + 4] = b'PE\0\0'
    names = list(section_names)
    if len(names) < 2:
        names += ['.rdata'] * (2 - len(names))
    characteristics = 0x2102 if dll else 0x102
    struct.pack_into('<HHIIIHH', image, at + 4, machine, len(names), 0, 0, 0, optional_size, characteristics)
    struct.pack_into('<H', image, optional, magic)
    struct.pack_into('<I', image, optional + 4, 0x200)
    struct.pack_into('<I', image, optional + 8, raw_rdata_size)
    struct.pack_into('<I', image, optional + 16, 0x1000)
    struct.pack_into('<I', image, optional + 20, 0x1000)
    struct.pack_into('<I', image, optional + 24, 0x2000 if pe32 else 0)
    struct.pack_into('<I', image, optional + 28, imagebase)
    struct.pack_into('<I', image, optional + 32, 0x1000)
    struct.pack_into('<I', image, optional + 36, 0x200)
    struct.pack_into('<HH', image, optional + 40, 6, 0)
    struct.pack_into('<HH', image, optional + 48, 6, 0)
    struct.pack_into('<I', image, optional + 56, size_of_image)
    struct.pack_into('<I', image, optional + 60, headers)
    struct.pack_into('<H', image, optional + 68, 3)
    struct.pack_into('<II', image, optional + 72, 0x100000, 0x1000)
    struct.pack_into('<II', image, optional + 80, 0x100000, 0x1000)
    struct.pack_into('<I', image, optional + 92, 16)
    directories = optional + (96 if pe32 else 112)
    if imports:
        struct.pack_into('<II', image, directories + 1 * 8, 0x2000, 20 * (len(imports) + 1))
    if export_off:
        struct.pack_into('<II', image, directories + 0 * 8, rva(export_off), export_size)
    if tls_off:
        struct.pack_into('<II', image, directories + 9 * 8, rva(tls_off), tls_size)
    if delay_imports:
        struct.pack_into('<II', image, directories + 13 * 8, delay_dir_rva, delay_dir_size)
    if dotnet:
        struct.pack_into('<II', image, directories + 14 * 8, 0x2000, 0x48)
    for index, name in enumerate(names):
        entry = table + index * 40
        image[entry:entry + 8] = name.encode('latin-1')[:8].ljust(8, b'\0')
        if index == 0:
            data, virtual_size, virtual_address, raw_offset, characteristics = text, len(text), 0x1000, headers, 0x60000020
        else:
            data, virtual_size, virtual_address, raw_offset, characteristics = rdata_bytes, len(rdata_bytes), 0x2000, headers + 0x200, 0x40000040
        struct.pack_into('<IIII', image, entry + 8, virtual_size, virtual_address, len(data), raw_offset)
        struct.pack_into('<II', image, entry + 32, 0, 0)
        struct.pack_into('<I', image, entry + 36, characteristics)
        image.extend(data)
    return bytes(image)


def text_functions(*bodies):
    """A .text section with each small function body at a 16-byte boundary; the first is RVA 0x1000."""
    text = bytearray(b'\xcc' * 0x200)
    for index, body in enumerate(bodies):
        start = index * 16
        self_check = len(body) <= 16
        assert self_check
        text[start:start + len(body)] = body
    return bytes(text)


RET = b'\xc3'


def mov_eax(value):
    return b'\xb8' + struct.pack('<I', value) + RET


def write_fixture(folder, name, **options):
    path = os.path.join(folder, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    options.setdefault('dll', True)
    options.setdefault('imagebase', 0x10000000)
    options.setdefault('code', text_functions(RET))
    with open(path, 'wb') as f:
        f.write(minimal_pe(**options))
    return path


def convert_main(*arguments):
    before = sys.argv
    output = io.StringIO()
    sys.argv = ['convert.py', *arguments]
    try:
        with contextlib.redirect_stdout(output):
            convert.main()
    finally:
        sys.argv = before
    return output.getvalue()


class ModuleSemanticsTests(unittest.TestCase):
    def expect_exit(self, function, *parts):
        with self.assertRaises(SystemExit) as caught:
            function()
        message = str(caught.exception)
        for part in parts:
            self.assertIn(part, message)
        return message

    def test_forwarded_exports_bridge_and_module_chains(self):
        with tempfile.TemporaryDirectory() as folder:
            write_fixture(folder, 'b.dll', imagebase=0x10400000, code=text_functions(RET, RET, RET), exports=[
                ('Real', 1, 0x1020), ('ToKernel', 2, 'KERNEL32.Sleep'),
                ('ToOrdinal', 3, 'COMCTL32.#17'), ('Hop', 4, 'COMCTL32.#17'),
            ])
            write_fixture(folder, 'a.dll', code=text_functions(RET, RET), exports=[
                ('Direct', 1, 'B.Real'), ('ToBridge', 2, 'B.ToKernel'), ('ByOrdinal', 3, 'B.#3'),
                ('Deep', 4, 'B.#4'), ('NamedBridge', 5, 'KERNEL32.GetTickCount'),
                ('D3DX', 6, 'd3dx9_43.D3DXCreateTexture'),
            ])
            exe = os.path.join(folder, 'game.exe')
            with open(exe, 'wb') as f:
                f.write(minimal_pe(imports=[('a', [1, 'ToBridge', 3, 'Deep', 'NamedBridge', 'D3DX'])], code=text_functions(RET)))
            exe_program = convert.Program(exe)
            modules = convert.discover_modules(exe, exe_program)
            self.assertEqual(sorted(os.path.basename(m.path) for m in modules), ['a.dll', 'b.dll'])
            guest_imports, linked = convert.resolve_imports(exe_program, modules)
            name_at_slot = {slot: name for slot, (_, name) in exe_program.imports.items()}
            self.assertEqual({name_at_slot[slot]: (library, name) for slot, library, name in guest_imports}, {
                'ToBridge': ('KERNEL32', 'Sleep'),
                '#3': ('COMCTL32', '#17'),
                'Deep': ('COMCTL32', '#17'),
                'NamedBridge': ('KERNEL32', 'GetTickCount'),
                'D3DX': ('D3DX9_43', 'D3DXCreateTexture'),
            })
            self.assertEqual({name_at_slot[slot]: address for slot, address in linked}, {'#1': 0x10401020})
            by_name = {os.path.basename(m.path): m for m in modules}
            self.assertEqual(by_name['a.dll'].export_starts(), set())
            self.assertEqual(by_name['b.dll'].export_starts(), {0x10401020})

    def test_plug_in_imports_from_the_program(self):
        with tempfile.TemporaryDirectory() as folder:
            write_fixture(folder, 'plug.dll', imagebase=0x10400000, imports=[('game', ['Gives'])], code=text_functions(RET), exports=[('Run', 1, 0x1000)])
            exe = write_fixture(folder, 'game.exe', dll=False, code=text_functions(RET, RET), exports=[('Gives', 1, 0x1020)])
            program, plug = convert.Program(exe), convert.Program(os.path.join(folder, 'plug.dll'))
            self.assertEqual(convert.resolve_imports(program, [plug]), ([], [(next(iter(plug.imports)), program.base + 0x1020)]))

    def test_forwarded_export_errors(self):
        def check(module_exports, depends, *parts, imports=('a', ['Bad'])):
            with tempfile.TemporaryDirectory() as folder:
                write_fixture(folder, 'a.dll', exports=module_exports)
                for name, exports in depends.items():
                    write_fixture(folder, name, exports=exports)
                exe = os.path.join(folder, 'game.exe')
                with open(exe, 'wb') as f:
                    f.write(minimal_pe(imports=[imports], code=text_functions(RET)))
                program = convert.Program(exe)
                modules = convert.discover_modules(exe, program)
                self.expect_exit(lambda: convert.resolve_imports(program, modules), *parts)

        check([('Bad', 1, 'NOSUCH.Thing')], {}, 'NOSUCH', 'not a converted module or a bridged library')
        check([('Bad', 1, 'KERNEL32.NotARealBridgeCall')], {}, 'which the bridge does not have')
        check([('Bad', 1, 'B.Missing')], {'b.dll': [('Other', 1, 0x1020)]}, 'B does not export Missing')
        check([('Bad', 1, 'NoDot')], {}, 'malformed forwarder')
        check([('Bad', 1, 'URLMON.URLDownloadToFileA')], {}, 'URLMon is not implemented')
        with tempfile.TemporaryDirectory() as folder:
            write_fixture(folder, 'a.dll', exports=[('X', 1, 'B.Y')])
            write_fixture(folder, 'b.dll', exports=[('Y', 1, 'A.X')])
            exe = os.path.join(folder, 'game.exe')
            with open(exe, 'wb') as f:
                f.write(minimal_pe(imports=[('a', ['X'])], code=text_functions(RET)))
            program = convert.Program(exe)
            modules = convert.discover_modules(exe, program)
            self.expect_exit(lambda: convert.resolve_imports(program, modules), 'loops back to itself')

    def test_tls_directory_and_module_tls_conversion(self):
        with tempfile.TemporaryDirectory() as folder:
            module = write_fixture(folder, 'mod.dll', code=text_functions(RET, mov_eax(5), RET), exports=[
                ('Real', 1, 0x1020),
            ], tls={'data': b'WXYZ', 'zeros': 16, 'callbacks': [0x1010]})
            exe = os.path.join(folder, 'game.exe')
            with open(exe, 'wb') as f:
                f.write(minimal_pe(imports=[('mod', ['Real'])], code=text_functions(RET, mov_eax(9), RET),
                                   tls={'data': b'ABCD', 'zeros': 8, 'callbacks': [0x1010]}))
            module_program = convert.Program(module)
            self.assertEqual(module_program.tls[1:3], (4, 16))
            self.assertEqual(module_program.callbacks, [0x10001010])
            self.assertEqual(module_program.tls[0], module_program.base + (module_program.tls[0] - module_program.base))
            image_at = module_program.tls[0] - module_program.base
            self.assertEqual(bytes(module_program.image[image_at:image_at + 4]), b'WXYZ')
            index_at = module_program.tls[3] - module_program.base
            self.assertEqual(bytes(module_program.image[index_at:index_at + 4]), b'\0' * 4)
            exe_program = convert.Program(exe)
            self.assertEqual(exe_program.tls[1:3], (4, 8))
            self.assertEqual(exe_program.callbacks, [0x401010])
            exe_data = exe_program.tls[0] - exe_program.base
            self.assertEqual(bytes(exe_program.image[exe_data:exe_data + 4]), b'ABCD')
            out = os.path.join(folder, 'out')
            convert_main(exe, out)
            with open(os.path.join(out, 'program.c')) as f:
                program_c = f.read()
            with open(os.path.join(out, 'program.h')) as f:
                program_h = f.read()
            data, size, zeros, index_at = module_program.tls
            self.assertIn(f'0x{data:x}u, 0x{size:x}u, 0x{zeros:x}u, 0x{index_at:x}u, guest_module_0_callbacks', program_c)
            self.assertIn('guest_module_0_callbacks[] = {0x10001010u, 0};', program_c)
            self.assertIn('sub_10001010', program_h)
            self.assertIn('sub_00401010', program_h)
            exe_tls = exe_program.tls
            self.assertIn('const uint32_t guest_tls[4] = {' + ', '.join(f'0x{v:x}u' for v in exe_tls) + '};', program_c)
            self.assertIn('guest_tls_callbacks[] = {0x401010u, 0x1u, 0};', program_c)

    def test_module_dllmain_dependencies_and_startup_flags(self):
        with tempfile.TemporaryDirectory() as folder:
            write_fixture(folder, 'b.dll', imagebase=0x10400000, exports=[('Helper', 1, 0x1020)])
            write_fixture(folder, 'a.dll', imports=[('b', ['Helper'])], exports=[('Start', 1, 0x1020)])
            extra = write_fixture(folder, 'extra.dll', imagebase=0x10800000, exports=[('Other', 1, 0x1020)])
            exe = os.path.join(folder, 'game.exe')
            with open(exe, 'wb') as f:
                f.write(minimal_pe(imports=[('a', ['Start'])], code=text_functions(RET)))
            out = os.path.join(folder, 'out')
            report = convert_main(exe, out, '--module', extra)
            self.assertIn('3 DLLs', report)
            with open(os.path.join(out, 'program.c')) as f:
                program_c = f.read()
            lines = {line.split('"')[1]: line for line in program_c.splitlines() if line.strip().startswith('{"')}
            self.assertIn('0x10401000u, 1u, guest_module_1_deps, 0u,', lines['b.dll'])
            self.assertIn('0x10001000u, 1u, guest_module_2_deps, 1u,', lines['a.dll'])
            self.assertIn('0x10801000u, 0u, guest_module_0_deps, 0u,', lines['extra.dll'])
            deps = [line for line in program_c.splitlines() if '_deps[]' in line]
            self.assertTrue(any('{1u}' in line for line in deps), deps)

    def test_subfolder_ocx_and_dll_discovery(self):
        with tempfile.TemporaryDirectory() as folder:
            write_fixture(folder, 'plugins/helper.dll', imagebase=0x10400000, exports=[('Helper', 1, 0x1020)])
            write_fixture(folder, 'plugins/widget.ocx', imports=[('helper', ['Helper'])], exports=[('Thing', 1, 0x1020)])
            write_fixture(folder, 'plugins/unrelated.ocx', exports=[('Ignored', 1, 0x1020)])
            write_fixture(folder, 'other/plugin.dll', imagebase=0x10800000, exports=[('Launch', 1, 0x1020)])
            write_fixture(folder, 'junk/unrelated.dll', exports=[('Ignored', 1, 0x1020)])
            exe = os.path.join(folder, 'game.exe')
            with open(exe, 'wb') as f:
                f.write(minimal_pe(imports=[('widget.ocx', ['Thing'])],
                                   delay_imports=[('plugin', ['Launch'])], code=text_functions(RET)))
            program = convert.Program(exe)
            self.assertIn(('WIDGET', 'Thing'), program.imports.values())
            self.assertIn(('PLUGIN', 'Launch'), program.imports.values())
            modules = convert.discover_modules(exe, program)
            self.assertEqual(sorted(os.path.basename(m.path) for m in modules), ['helper.dll', 'plugin.dll', 'widget.ocx'])
            guest_imports, linked = convert.resolve_imports(program, modules)
            self.assertEqual(guest_imports, [])
            all_slots = {slot: name for slot, (_, name) in program.imports.items()}
            for module in modules:
                all_slots.update({slot: name for slot, (_, name) in module.imports.items()})
            targets = {all_slots[slot]: address for slot, address in linked}
            self.assertEqual(targets, {'Thing': 0x10001020, 'Launch': 0x10801020, 'Helper': 0x10401020})
            # A module passed by hand is converted as well, including its own imports.
            exe2 = os.path.join(folder, 'plain.exe')
            with open(exe2, 'wb') as f:
                f.write(minimal_pe(code=text_functions(RET)))
            plain = convert.Program(exe2)
            requested = convert.discover_modules(exe2, plain, [os.path.join(folder, 'plugins/unrelated.ocx')])
            self.assertEqual([os.path.basename(m.path) for m in requested], ['unrelated.ocx'])
            requested = convert.discover_modules(exe2, plain, [os.path.join(folder, 'plugins/widget.ocx')])
            self.assertEqual(sorted(os.path.basename(m.path) for m in requested), ['helper.dll', 'widget.ocx'])

    def test_proxy_dll_policy(self):
        with tempfile.TemporaryDirectory() as folder:
            write_fixture(folder, 'ws2_32.dll', exports=[('send', 1, 0x1020)])
            write_fixture(folder, 'kernel32.dll', exports=[('Sleep', 1, 0x1020)])
            write_fixture(folder, 'd3dx9_43.dll', exports=[('D3DXCreateTexture', 1, 0x1020)])
            exe = os.path.join(folder, 'game.exe')
            with open(exe, 'wb') as f:
                f.write(minimal_pe(imports=[('ws2_32', ['send']), ('kernel32', ['Sleep']),
                                            ('d3dx9_43', ['D3DXCreateTexture'])], code=text_functions(RET)))
            program = convert.Program(exe)
            # A bridged library always uses the kit's bridge, even when a copy ships beside the exe.
            modules = convert.discover_modules(exe, program)
            self.assertEqual(modules, [])
            guest_imports, linked = convert.resolve_imports(program, modules)
            slots = {slot: name for slot, (_, name) in program.imports.items()}
            self.assertEqual({slots[slot]: (library, name) for slot, library, name in guest_imports}, {
                'send': ('WS2_32', 'send'), 'Sleep': ('KERNEL32', 'Sleep'),
                'D3DXCreateTexture': ('D3DX9_43', 'D3DXCreateTexture'),
            })
            self.assertEqual(linked, [])
            out = os.path.join(folder, 'out')
            report = convert_main(exe, out)
            self.assertNotIn('ws2_32.dll', report)
            # Explicit --module converts a bridged-name local file in place of the bridge.
            program2 = convert.Program(exe)
            explicit = convert.discover_modules(exe, program2, [os.path.join(folder, 'ws2_32.dll')])
            self.assertEqual([os.path.basename(m.path) for m in explicit], ['ws2_32.dll'])
            program2 = convert.Program(exe)
            explicit = convert.discover_modules(exe, program2, [os.path.join(folder, 'kernel32.dll')])
            self.assertIn('kernel32.dll', [os.path.basename(m.path) for m in explicit])
            # An unused local copy beside the exe is not converted.
            exe2 = os.path.join(folder, 'unused.exe')
            with open(exe2, 'wb') as f:
                f.write(minimal_pe(imports=[('kernel32', ['Sleep'])], code=text_functions(RET)))
            program3 = convert.Program(exe2)
            self.assertEqual(convert.discover_modules(exe2, program3), [])
            # An unconvertible shipped copy of a bridged name is ignored unless passed by hand, where it is a clear error.
            bad = os.path.join(folder, 'bad.exe')
            with open(bad, 'wb') as f:
                f.write(minimal_pe(imports=[('ws2_32', ['send'])], code=text_functions(RET)))
            with open(os.path.join(folder, 'ws2_32.dll'), 'wb') as f:
                f.write(minimal_pe(machine=0x8664, magic=0x20b, dll=True))
            bad_program = convert.Program(bad)
            self.assertEqual(convert.discover_modules(bad, bad_program), [])
            bad_program = convert.Program(bad)
            self.expect_exit(lambda: convert.discover_modules(bad, bad_program, [os.path.join(folder, 'ws2_32.dll')]),
                             'ws2_32.dll')


class FormatTests(unittest.TestCase):
    def test_program_error_formats(self):
        dos = bytearray(0x80)
        dos[0:2] = b'MZ'
        struct.pack_into('<I', dos, 0x3c, 0x40)
        self.assertIn('DOS program', convert.program_error(bytes(dos)))
        ne = bytearray(dos)
        ne[0x40:0x42] = b'NE'
        self.assertIn('16-bit Windows program', convert.program_error(bytes(ne)))
        le = bytearray(dos)
        le[0x40:0x42] = b'LE'
        self.assertIn('32-bit DOS program', convert.program_error(bytes(le)))
        self.assertIn('64-bit x86', convert.program_error(minimal_pe(machine=0x8664, magic=0x20b)))
        self.assertIn('64-bit ARM', convert.program_error(minimal_pe(machine=0xaa64, magic=0x20b)))
        self.assertIn('.NET', convert.program_error(minimal_pe(dotnet=True)))
        self.assertIsNone(convert.program_error(minimal_pe()))
        with open(os.path.join(ROOT, 'games/skifree/ski32.exe'), 'rb') as f:
            self.assertIsNone(convert.program_error(f.read()))

    def test_rejects_unsupported_imports_and_packed_sections(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, 'uses_urlmon.exe')
            with open(path, 'wb') as f:
                f.write(minimal_pe(imports=[('URLMON', ['URLDownloadToFileA'])]))
            with self.assertRaises(SystemExit) as caught:
                convert.Program(path)
            self.assertIn('imports urlmon.dll: URLMon is not implemented', str(caught.exception))
            packed = os.path.join(folder, 'packed.exe')
            with open(packed, 'wb') as f:
                f.write(minimal_pe(section_names=('.UPX0', '.UPX1')))
            with self.assertRaises(SystemExit) as caught:
                convert.Program(packed)
            self.assertIn('packed with UPX', str(caught.exception))

    def test_catalog_consistency(self):
        self.assertFalse(convert.BRIDGED_LIBRARIES & set(convert.UNSUPPORTED_LIBRARIES))
        self.assertLessEqual({'d3d8', 'd3d12'}, convert.BRIDGED_LIBRARIES)
        convert.check_imports('game.exe', [('WININET', 'InternetOpenA'), ('OPENGL32', 'wglCreateContext')])
        with self.assertRaises(SystemExit):
            convert.check_imports('game.exe', [('OPENGL32', 'wglCreateContext'), ('URLMON', 'URLDownloadToFileA')])
        opengl = {'glBegin', 'glAccum', 'glActiveShaderProgram', 'glWindowPos3s', 'gluPerspective', 'wglSwapBuffers', 'SetPixelFormat'}
        self.assertFalse(opengl - convert.bridge_calls() | opengl - survey.bridge_calls() | opengl - survey.bridge_calls_64())
        self.assertGreater(len(bridge_lists.opengl_names()), 1200)
        missing = {what for _, what, _, state, *_ in survey.LIBRARIES if state == survey.MISSING}
        for what in ('D3DX10', 'Vulkan', 'web downloads', 'Direct3D retained mode'):
            self.assertIn(what, missing)
        self.assertNotIn('Direct3D 3 to 7', missing)
        self.assertNotIn('Direct3D 12', missing)


class SurveyTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.have = survey.bridge_calls()
        cls.kit = survey.kit_calls()

    def survey_file(self, folder, name='game.exe', imports=(), siblings=(), **options):
        path = os.path.join(folder, name)
        with open(path, 'wb') as f:
            f.write(minimal_pe(imports=imports, **options))
        for sibling in siblings:
            asked = dict(imports).get(os.path.splitext(sibling)[0], ())
            write_fixture(folder, sibling, exports=[(name, i + 1, 0x1000) for i, name in enumerate(asked)])
        return survey.survey(path, self.have, self.kit)

    def findings(self, result, kind=None, what=None):
        return [f for f in result['found']
                if (kind is None or f['kind'] == kind) and (what is None or f['what'] == what)]

    def test_a_64_bit_program_is_told_about_its_own_bridge(self):
        with tempfile.TemporaryDirectory() as folder:
            result = self.survey_file(folder, machine=0x8664, magic=0x20b)
            found = self.findings(result, 'processor')
            self.assertEqual([(f['what'], f['state']) for f in found], [('64-bit x86', survey.PART)]) # it runs, with a younger bridge
            self.assertIn('a bridge of their own', found[0]['more'])
            arm = self.findings(self.survey_file(folder, machine=0xaa64, magic=0x20b), 'processor')
            self.assertEqual([(f['what'], f['state']) for f in arm], [('64-bit ARM', survey.MISSING)])
        names = survey.bridge_calls_64()
        self.assertTrue({'CreateFileW', 'Direct3DCreate9', '__CxxFrameHandler4', 'fopen', 'strtol', 'PathCombineW'} <= names)
        self.assertNotIn('raw___CxxFrameHandler3', names)
        self.assertNotIn('__CxxFrameHandler4', self.have)

    def test_module_runtime_and_middleware_findings(self):
        with tempfile.TemporaryDirectory() as folder:
            result = self.survey_file(folder, imports=[
                ('msvcr90', ['malloc']), ('mkdll', ['Thing']), ('d3d8', ['Direct3DCreate8']),
                ('d3dx9_43', ['D3DXCreateTextureFromFileInMemory']), ('binkw32', ['BinkOpen']),
                ('mss32', ['AIL_startup']), ('physxcore', ['NxCreatePhysicsSDK']),
            ], siblings=('msvcr90.dll', 'mkdll.dll'))
            libraries = {f['what']: f for f in self.findings(result, 'library')}
            self.assertEqual(libraries['msvcr90.dll']['state'], survey.PART)
            self.assertIn("bridge is used instead", libraries['msvcr90.dll']['more'])
            self.assertEqual(libraries['mkdll.dll']['state'], survey.PART)
            self.assertIn('converted as a module', libraries['mkdll.dll']['more'])
            self.assertEqual([f['state'] for f in self.findings(result, 'graphics', 'Direct3D 8')], [survey.PART])
            self.assertTrue(self.findings(result, 'graphics', 'D3DX9'))
            self.assertTrue(self.findings(result, 'video', 'Bink video'))
            self.assertTrue(self.findings(result, 'sound', 'Miles Sound System'))
            self.assertTrue(self.findings(result, 'system', 'PhysX'))

    def test_what_a_game_can_go_without(self):
        state = lambda result, what: [f['state'] for f in result['found'] if f['what'] == what]
        with tempfile.TemporaryDirectory() as folder:
            gl = ('opengl32', ['wglCreateContext'])
            both = self.survey_file(folder, imports=[gl, ('d3d9', ['Direct3DCreate9']), ('advapi32', ['RegOpenKeyExA', 'RegNotifyChangeKeyValue']),
                                                     ('winmm', ['waveInOpen']), ('dnsapi', ['DnsFree'])])
            self.assertEqual((state(both, 'OpenGL'), state(both, 'opengl32.dll'), state(both, 'registry')), ([survey.PART], [], [survey.PART]))
            self.assertEqual((state(both, 'waveIn recording'), state(both, 'web')), ([survey.WORKS], [survey.OPTIONAL]))
            self.assertFalse([f for f in both['found'] if f['state'] == survey.MISSING])
            self.assertEqual(state(self.survey_file(folder, imports=[gl]), 'OpenGL'), [survey.PART])
            vulkan = ('vulkan-1', ['vkCreateInstance'])
            self.assertEqual(state(self.survey_file(folder, imports=[vulkan]), 'Vulkan'), [survey.MISSING])
            self.assertEqual(state(self.survey_file(folder, imports=[vulkan, ('d3d9', ['Direct3DCreate9'])]), 'Vulkan'), [survey.OPTIONAL])
            os.makedirs(os.path.join(folder, 'game_Data/Mono'))
            with open(os.path.join(folder, 'game_Data/Mono/mono.dll'), 'wb') as f:
                f.write(b'MZ')
            self.assertEqual(state(self.survey_file(folder), 'Mono'), [survey.MISSING])

    def test_miles_plug_ins_are_modules(self):
        with tempfile.TemporaryDirectory() as folder:
            os.makedirs(os.path.join(folder, 'mss'))
            for name, data in (('game.exe', minimal_pe(imports=[('mss32', ['AIL_startup'])], code=text_functions(RET))),
                               ('Mss32.dll', minimal_pe(dll=True, code=text_functions(RET))), ('mss/Mp3dec.asi', minimal_pe(dll=True, code=text_functions(RET))),
                               ('mss/notes.flt', b'not a program')):
                with open(os.path.join(folder, name), 'wb') as f:
                    f.write(data)
            exe = os.path.join(folder, 'game.exe')
            found = convert.discover_modules(exe, convert.Program(exe))
            self.assertEqual([os.path.basename(m.path) for m in found], ['Mss32.dll', 'Mp3dec.asi'])

    def test_direct3d_3_to_7_is_told_by_its_identifiers(self):
        draw = ('ddraw', ['DirectDrawCreate'])
        nop, light = b'\x90' * 32, convert.identifier(convert.DIRECT3D_LIGHT)
        three, seven = (convert.identifier(convert.DIRECT3D_IDENTIFIERS[version]) for version in (6, 7))
        with tempfile.TemporaryDirectory() as folder:
            def found(code, **options):
                result = self.survey_file(folder, imports=[draw], code=code.ljust(0x200, b'\x90'), **options)
                self.assertTrue(self.findings(result, 'graphics', 'DirectDraw'))
                return self.findings(result, 'graphics', 'Direct3D 3 to 7')
            self.assertEqual(found(nop), [])
            one, = found(nop + seven)
            self.assertEqual(one['state'], survey.PART)
            self.assertIn('version 7', one['more'])
            both, = found(nop + three + seven)
            self.assertIn('versions 6 and 7', both['more'])
            # The whole library of identifiers is in it, and it points to none of them, or to one.
            self.assertEqual(found(nop + light + three + seven), [])
            path = os.path.join(folder, 'game.exe')
            pe = survey.pefile.PE(path, fast_load=True)
            data = pe.__data__[:]
            address = pe.OPTIONAL_HEADER.ImageBase + pe.get_rva_from_offset(data.find(three))
            pe.close()
            one, = found(b'\x68' + address.to_bytes(4, 'little') + nop[5:] + light + three + seven)
            self.assertIn('version 6', one['more'])
            # A library of the game asks for it.
            self.assertEqual(found(nop), [])
            with open(os.path.join(folder, 'renderer.dll'), 'wb') as f:
                f.write(minimal_pe(dll=True, code=(nop + seven).ljust(0x200, b'\x90')))
            self.assertIn('renderer.dll', found(nop)[0]['more'])
            retained = self.survey_file(folder, imports=[draw, ('d3drm', ['Direct3DRMCreate'])])
            self.assertEqual([f['state'] for f in self.findings(retained, 'graphics', 'Direct3D retained mode')], [survey.MISSING])

    def test_direct3d_10_findings(self):
        self.assertLessEqual({'d3d10', 'd3d10_1', 'd3d10core'}, convert.BRIDGED_LIBRARIES)
        self.assertLessEqual({'D3D10CreateDevice', 'D3D10CreateDeviceAndSwapChain', 'D3D10CreateDevice1', 'D3D10CreateDeviceAndSwapChain1',
                              'D3D10CreateBlob', 'D3D10CompileShader', 'D3D10ReflectShader'}, self.have)
        with tempfile.TemporaryDirectory() as folder:
            result = self.survey_file(folder, imports=[('d3d10_1', ['D3D10CreateDevice1']), ('d3dx10_43', ['D3DX10CreateTextureFromMemory'])])
            ten, = self.findings(result, 'graphics', 'Direct3D 10')
            self.assertEqual(ten['state'], survey.PART)
            self.assertIn('effects framework', ten['more'])
            extra, = self.findings(result, 'graphics', 'D3DX10')
            self.assertEqual(extra['state'], survey.MISSING)

    def test_era_feature_findings(self):
        with tempfile.TemporaryDirectory() as folder:
            result = self.survey_file(folder, imports=[
                ('winmm', ['waveOutOpen', 'waveInOpen', 'mciSendStringA', 'joyGetPosEx']),
                ('user32', ['RegisterRawInputDevices']),
                ('advapi32', ['RegOpenKeyExA']),
                ('kernel32', ['CreateFileW']),
                ('shell32', ['SHGetFolderPathW']),
            ])
            self.assertTrue(self.findings(result, 'sound', 'waveOut playback'))
            self.assertTrue(self.findings(result, 'microphone', 'waveIn recording'))
            self.assertTrue(self.findings(result, 'sound', 'MCI media commands'))
            joystick, = self.findings(result, 'input', 'legacy joystick')
            self.assertEqual(joystick['state'], survey.WORKS)
            self.assertTrue(self.findings(result, 'input', 'raw input'))
            self.assertTrue(self.findings(result, 'system', 'registry'))
            self.assertTrue(self.findings(result, 'system', 'wide-character files and paths'))
            self.assertTrue(self.findings(result, 'system', 'shell folders'))

    def test_raw_input_works(self):
        calls = ['RegisterRawInputDevices', 'GetRegisteredRawInputDevices', 'GetRawInputData', 'GetRawInputBuffer', 'GetRawInputDeviceList',
                 'GetRawInputDeviceInfoA', 'GetRawInputDeviceInfoW', 'DefRawInputProc']
        self.assertLessEqual(set(calls), self.have)
        self.assertLessEqual(set(calls), self.kit)
        with tempfile.TemporaryDirectory() as folder:
            for asked in calls:
                result = self.survey_file(folder, imports=[('user32', [asked])])
                found, = self.findings(result, 'input', 'raw input')
                self.assertEqual((found['state'], found['more']), (survey.WORKS, ''))
                self.assertFalse(result['missing_calls'])

    def test_shipped_proxy_and_subfolder_module_findings(self):
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, 'game.exe')
            with open(path, 'wb') as f:
                f.write(minimal_pe(imports=[('ws2_32', ['send']), ('kernel32', ['Sleep']),
                                            ('widget', ['Thing']), ('msvcr90', ['malloc'])],
                                   code=text_functions(RET)))
            for name, call in (('ws2_32.dll', 'send'), ('kernel32.dll', 'Sleep'), ('plugins/widget.ocx', 'Thing'), ('runtime/msvcr90.dll', 'malloc')):
                write_fixture(folder, name, exports=[(call, 1, 0x1000)])
            result = survey.survey(path, self.have, self.kit)
            libraries = {f['what']: f for f in self.findings(result, 'library')}
            self.assertEqual(libraries['msvcr90.dll, ws2_32.dll']['state'], survey.PART)
            self.assertIn("bridge is used instead", libraries['msvcr90.dll, ws2_32.dll']['more'])
            self.assertEqual(libraries['kernel32.dll']['state'], survey.PART)
            self.assertIn('KnownDLL', libraries['kernel32.dll']['more'])
            self.assertEqual(libraries['widget.ocx']['state'], survey.PART)
            self.assertIn('converted as a module', libraries['widget.ocx']['more'])

    def test_repack_and_dos_wrapper_findings(self):
        with tempfile.TemporaryDirectory() as folder:
            result = self.survey_file(folder, siblings=('Password.txt', 'Step 2 - Extract Setup.rar', 'Data_xe.bin'))
            self.assertFalse(self.findings(result, 'package'))  # the program itself is there and can be read
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, 'game.exe')
            dos = bytearray(0x80)
            dos[0:2] = b'MZ'
            struct.pack_into('<I', dos, 0x3c, 0x40)
            with open(path, 'wb') as f:
                f.write(dos)
            with open(os.path.join(folder, 'dosbox.conf'), 'wb') as f:
                f.write(b'')
            result = survey.survey(path, self.have, self.kit)
            self.assertTrue(self.findings(result, 'processor', 'DOS program'))
            self.assertTrue(self.findings(result, 'engine', 'DOSBox or wrapper bundle'))


def _strip_c_comments(text):
    text = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


def _split_c_args(text):
    parts, start, depth, string, escape = [], 0, 0, False, False
    for index, ch in enumerate(text):
        if string:
            if escape:
                escape = False
            elif ch == '\\':
                escape = True
            elif ch == '"':
                string = False
        elif ch == '"':
            string = True
        elif ch in '({[':
            depth += 1
        elif ch in ')}]':
            depth -= 1
        elif ch == ',' and depth == 0:
            parts.append(text[start:index].strip())
            start = index + 1
    tail = text[start:].strip()
    if tail:
        parts.append(tail)
    return parts


def _parse_c_macros(text):
    joined = re.sub(r'\\\n', '', text)
    clean = _strip_c_comments(joined)
    macros = {}
    for match in re.finditer(r'^\s*#\s*define\s+(\w+)(?:\(([^)]*)\))?\s*(.*)$', clean, flags=re.M):
        macros[match.group(1)] = (match.group(2), match.group(3).strip())
    return macros, clean


def _expand_table_entry(entry, macros, depth=0):
    if depth > 30:
        return [entry]
    entry = entry.strip()
    match = re.match(r'^(\w+)\s*\((.*)\)$', entry, flags=re.S)
    if not match or match.group(1) not in macros:
        return [entry]
    params, body = macros[match.group(1)]
    if params is None:
        names, args, variadic = [], [], False
    else:
        names = [part.strip() for part in params.split(',')] if params.strip() else []
        args = _split_c_args(match.group(2))
        variadic = bool(names and names[-1] == '...')
    if variadic:
        fixed = names[:-1]
        if len(args) < len(fixed):
            return [entry]
        replacements = dict(zip(fixed, args[:len(fixed)]))
        replacements['__VA_ARGS__'] = ', '.join(args[len(fixed):])
        names = fixed + ['__VA_ARGS__']
    else:
        if len(names) != len(args):
            return [entry]
        replacements = dict(zip(names, args))
    for name in names:
        if name != '__VA_ARGS__':
            body = re.sub(r'(?<!#)#\s*' + re.escape(name) + r'\b', '"' + replacements[name] + '"', body)
    body = re.sub(r'(\w+)\s*##\s*(\w+)',
                  lambda m: replacements.get(m.group(1), m.group(1)) + replacements.get(m.group(2), m.group(2)), body)
    for name in names:
        body = re.sub(r'\b' + re.escape(name) + r'\b', lambda m, value=replacements[name]: value, body)
    result = []
    for part in _split_c_args(body):
        result.extend(_expand_table_entry(part, macros, depth + 1))
    return result


def bridge_interface_rows():
    """Interface -> [(method, entry tail)] in bridge table order, from convert/bridge/bridge_*.cpp."""
    builtins = {
        'CALL': ('name', '{#name, automatic<name>}'),
        'OWN': ('name', '{#name, bridge_##name}'),
        'ABSENT': ('name, arguments, result, error, why', '{#name, absent}'),
        'BUFFERS': ('name, mask', '{#name, automatic<name, mask>}'),
        'METHOD': ('I, name', '{#I "::" #name, automatic_method<I, &I::name>}'),
        'OWN_METHOD': ('I, name', '{#I "::" #name, bridge_##I##_##name}'),
    }
    for path in sorted(glob.glob(os.path.join(ROOT, 'convert', 'bridge', 'bridge*.h'))):
        with open(path, encoding='utf-8') as source:
            shared, _ = _parse_c_macros(source.read())
        builtins = {**{name: macro for name, macro in shared.items() if '::' in macro[1]}, **builtins}
    rows = {}
    for path in sorted(glob.glob(os.path.join(ROOT, 'convert', 'bridge', 'bridge_*.cpp'))):
        with open(path, encoding='utf-8') as source:
            text = source.read()
        macros, clean = _parse_c_macros(text)
        macros = {**builtins, **macros}
        starts = []
        for match in re.finditer(r'BRIDGE_TABLE\s*\([^)]*\)\s*\{', clean):
            starts.append(match.end())
        for match in re.finditer(r'extern\s+"C"\s+const\s+Bridge\s+\w+\s*\[\s*\]\s*=\s*\{', clean):
            starts.append(match.end())
        for start in sorted(starts):
            depth, end = 1, start
            while end < len(clean) and depth:
                if clean[end] == '{':
                    depth += 1
                elif clean[end] == '}':
                    depth -= 1
                end += 1
            for raw in _split_c_args(clean[start:end - 1]):
                if not raw:
                    continue
                for entry in _expand_table_entry(raw, macros):
                    entry = entry.strip()
                    previous = None
                    while previous != entry:
                        previous, entry = entry, re.sub(r'"\s*"', '', entry)
                    inner = entry[1:-1].strip() if entry.startswith('{') and entry.endswith('}') else entry
                    match = re.match(r'^"((?:\\.|[^"\\])*)"\s*,\s*(.*)$', inner, flags=re.S)
                    if not match or '::' not in match.group(1):
                        continue
                    interface, method = match.group(1).split('::', 1)
                    rows.setdefault(interface, []).append((method, match.group(2).strip(), path))
    return rows


def _expand_method_macros(text):
    """Puts the methods that several versions of an interface share, which are written once in a macro, into each of them."""
    macros, _ = _parse_c_macros(text)
    text = re.sub(r'^[ \t]*#[ \t]*define\b(?:[^\n\\]|\\.)*(?:\\\n(?:[^\n\\]|\\.)*)*', '', text, flags=re.M)
    text = re.sub(r'^(DECLARE_INTERFACE_.*\n)#endif\n', r'\1', text, flags=re.M)
    for name, (params, body) in macros.items():
        if 'STDMETHOD' not in body:
            continue
        for inner, (_, more) in macros.items():
            if inner != name and 'STDMETHOD' in more:
                body = re.sub(r'\b' + inner + r'\b', lambda m, more=more: more, body)
        names = [part.strip() for part in params.split(',')] if params else []

        def expanded(match, body=body, names=names):
            for one, argument in zip(names, _split_c_args(match.group(2) or '')):
                body = re.sub(r'\b' + one + r'\b', lambda m, argument=argument: argument, body)
            return match.group(1) + body + '\n'
        text = re.sub(r'^([ \t]+)' + name + (r'\(((?:[^()]|\([^()]*\))*)\)' if names else r'\b()'), expanded, text, flags=re.M)
    return text


def interface_headers():
    """Interface -> method names from the kit's public DirectX/COM headers, bases first."""
    files = (
        'kit/include_d3d9/d3d9_c.h',
        'kit/include_d3d8/d3d8.h',
        'kit/src/platform/posix/include/ddraw.h',
        'kit/src/platform/posix/include/ddraw7.h',
        'kit/src/platform/posix/include/ddraw4.h',
        'kit/include_d3d7/d3d.h',
        'kit/src/platform/posix/include/dinput.h',
        'kit/src/platform/posix/include/dsound.h',
        'kit/src/platform/posix/include/dsound8.h',
        'kit/src/platform/posix/include/rr95_win32/ddraw_classes.h',
        'kit/src/platform/posix/include/rr95_win32/dsound_classes.h',
        'kit/include_d3d12/dxgi.h',
    )
    expected = {}
    for relative in files:
        with open(os.path.join(ROOT, relative), encoding='utf-8') as source:
            text = _strip_c_comments(_expand_method_macros(source.read()))
        for match in re.finditer(r'typedef\s+struct\s+(\w+)Vtbl\s*\{(.*?)\}\s*\1Vtbl\s*;', text, flags=re.S):
            methods = re.findall(r'\(\s*STDMETHODCALLTYPE\s*\*\s*(\w+)\s*\)', match.group(2))
            if not methods:
                methods = re.findall(r'\(\s*\*\s*(\w+)\s*\)', match.group(2))
            if methods:
                expected.setdefault(match.group(1), methods)
        for match in re.finditer(r'DECLARE_INTERFACE_\s*\(\s*(\w+)\s*,\s*(\w+)\s*\)\s*\{', text):
            start, depth, end = match.end(), 1, match.end()
            while end < len(text) and depth:
                if text[end] == '{':
                    depth += 1
                elif text[end] == '}':
                    depth -= 1
                end += 1
            body = text[start:end - 1]
            methods = [m.group(1) for m in re.finditer(r'STDMETHOD(?:_\s*\([^,]+,\s*|\s*\(\s*)(\w+)\s*\)', body)]
            if methods:
                expected.setdefault(match.group(1), methods)
        for match in re.finditer(r'\bstruct\s+(\w+)\s*:\s*(?:public\s+)?(\w+)\s*\{', text):
            start, depth, end = match.end(), 1, match.end()
            while end < len(text) and depth:
                if text[end] == '{':
                    depth += 1
                elif text[end] == '}':
                    depth -= 1
                end += 1
            methods = []
            for line in text[start:end - 1].splitlines():
                found = (re.search(r'STDMETHOD\s*\(\s*(\w+)\s*\)', line)
                         or re.search(r'STDMETHOD_\s*\(\s*[^,]+\s*,\s*(\w+)\s*\)', line))
                if found:
                    methods.append(found.group(1))
            if methods:
                base = match.group(2)
                if base in expected and methods[0] != 'QueryInterface':
                    methods = expected[base] + methods
                elif base == 'IUnknown' and methods[0] != 'QueryInterface':
                    methods = ['QueryInterface', 'AddRef', 'Release'] + methods
                expected.setdefault(match.group(1), methods)
    expected.setdefault('IUnknown', ['QueryInterface', 'AddRef', 'Release'])
    return {name: [re.sub(r'^Kit(GetDesc\d*)$', r'\1', method) for method in methods]
            for name, methods in expected.items()}


class ComVtableOrderTests(unittest.TestCase):
    def test_bridge_com_tables_match_interface_method_order(self):
        rows = bridge_interface_rows()
        headers = {**interface_headers(), **xaudio2_headers()}
        self.assertIn('IDirect3DDevice9', rows)
        for interface in xaudio2_headers():
            if not re.search(r'Callback$|^IXAudio2Voice', interface):  # the program's own, and what the voices have in common
                self.assertIn(interface, rows)
        for interface in ('IDirectDraw4', 'IDirectDrawSurface7', 'IDirect3D3', 'IDirect3DDevice7', 'IDirect3DViewport3', 'IDirect3DVertexBuffer7'):
            self.assertIn(interface, rows)
            self.assertIn(interface, headers)
        errors = []
        # The wide DirectInput interfaces have the same rows as their A versions.
        wide = {'IDirectInput8W': 'IDirectInput8A', 'IDirectInputDevice8W': 'IDirectInputDevice8A'}
        prefixes = {
            'IDirectDraw2': 'IDirectDraw',
            'IDirectDrawSurface2': 'IDirectDrawSurface',
            'IDirectDrawSurface3': 'IDirectDrawSurface',
            'IDirectDrawSurface4': 'IDirectDrawSurface',
        }
        # Documented reflection child structs are plain value-like interfaces without IUnknown methods.
        no_iunknown = {
            'ID3D10ShaderReflectionConstantBuffer', 'ID3D10ShaderReflectionVariable', 'ID3D10ShaderReflectionType',
            'ID3D11ShaderReflectionConstantBuffer', 'ID3D11ShaderReflectionVariable', 'ID3D11ShaderReflectionType',
        } | {f'IXAudio2{kind}Voice_{version}' for kind in ('Source', 'Submix', 'Mastering') for version in (3, 7, 8)}
        for interface, entries in rows.items():
            methods = [entry[0] for entry in entries]
            if interface not in no_iunknown and methods[:3] != ['QueryInterface', 'AddRef', 'Release']:
                errors.append(f'{interface}: first three rows are {methods[:3]}, not IUnknown')
            for index, (method, tail, path) in enumerate(entries):
                found = re.search(r'\b(?:method|set_objects|get_objects|create_described|create_view|create_resource|get_private_data|get_private_data_9|get_private_data_ddraw|set_private_data_ddraw|set_private_interface|set_private_data_9)<(\d+(?:\s*\+\s*\d+)?)\b', tail)
                if found and sum(map(int, found.group(1).split('+'))) != index:
                    errors.append(f'{interface}::{method} row {index} says slot {found.group(1)} ({os.path.basename(path)})')
            expected = headers.get(wide.get(interface, interface))
            if expected is not None:
                if methods != expected:
                    errors.append(f'{interface}: bridge rows {methods[:8]}... ({len(methods)}) != header {expected[:8]}... ({len(expected)})')
            elif interface in prefixes:
                base = headers.get(prefixes[interface])
                if base and methods[:len(base)] != base:
                    errors.append(f'{interface}: bridge rows do not start with {prefixes[interface]} in header order')
        self.assertFalse(errors, '\n'.join(errors))


if __name__ == '__main__':
    unittest.main()
