#!/usr/bin/env python3
"""Headless checks for converter format/library rejection and survey.py findings."""
import os
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'convert'))
import convert
import survey


def align(value, alignment):
    return (value + alignment - 1) & ~(alignment - 1)


def minimal_pe(imports=(), section_names=('.text', '.rdata'), machine=0x14c, magic=0x10b, dotnet=False):
    """Build a small PE32 (or header-only PE64) with named imports, enough for pefile and Program."""
    imports = list(imports)
    pe32 = magic == 0x10b
    optional_size = 0xE0 if pe32 else 0xF0
    at = 0x80
    optional = at + 0x18
    table = optional + optional_size
    headers = align(table + 40 * max(2, len(section_names)), 0x200)
    text = b'\xc3' + b'\xcc' * 0x1ff
    rdata = bytearray(0x4000)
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
            struct.pack_into('<I', rdata, ilt + item * 4, rva(hint))
            struct.pack_into('<I', rdata, iat + item * 4, rva(hint))
    raw_rdata_size = align(max(0x200, pos), 0x200)
    rdata_bytes = bytes(rdata[:raw_rdata_size])
    image = bytearray(headers)
    image[0:2] = b'MZ'
    struct.pack_into('<I', image, 0x3c, at)
    image[at:at + 4] = b'PE\0\0'
    names = list(section_names)
    if len(names) < 2:
        names += ['.rdata'] * (2 - len(names))
    struct.pack_into('<HHIIIHH', image, at + 4, machine, len(names), 0, 0, 0, optional_size, 0x102)
    struct.pack_into('<H', image, optional, magic)
    struct.pack_into('<I', image, optional + 4, 0x200)  # SizeOfCode
    struct.pack_into('<I', image, optional + 8, raw_rdata_size)  # SizeOfInitializedData
    struct.pack_into('<I', image, optional + 16, 0x1000)  # AddressOfEntryPoint
    struct.pack_into('<I', image, optional + 20, 0x1000)  # BaseOfCode
    struct.pack_into('<I', image, optional + 24, 0x2000 if pe32 else 0)  # BaseOfData
    struct.pack_into('<I', image, optional + 28, 0x400000)  # ImageBase
    struct.pack_into('<I', image, optional + 32, 0x1000)  # SectionAlignment
    struct.pack_into('<I', image, optional + 36, 0x200)  # FileAlignment
    struct.pack_into('<HH', image, optional + 40, 6, 0)
    struct.pack_into('<HH', image, optional + 48, 6, 0)
    struct.pack_into('<I', image, optional + 56, 0x3000)  # SizeOfImage
    struct.pack_into('<I', image, optional + 60, headers)  # SizeOfHeaders
    struct.pack_into('<H', image, optional + 68, 3)  # Subsystem
    struct.pack_into('<II', image, optional + 72, 0x100000, 0x1000)
    struct.pack_into('<II', image, optional + 80, 0x100000, 0x1000)
    struct.pack_into('<I', image, optional + 92, 16)  # NumberOfRvaAndSizes
    directories = optional + (96 if pe32 else 112)
    if imports:
        struct.pack_into('<II', image, directories + 1 * 8, 0x2000, 20 * (len(imports) + 1))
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
            path = os.path.join(folder, 'uses_wininet.exe')
            with open(path, 'wb') as f:
                f.write(minimal_pe(imports=[('WININET', ['InternetOpenA'])]))
            with self.assertRaises(SystemExit) as caught:
                convert.Program(path)
            self.assertIn('imports wininet.dll', str(caught.exception))
            self.assertIn('WinINet is not implemented', str(caught.exception))
            packed = os.path.join(folder, 'packed.exe')
            with open(packed, 'wb') as f:
                f.write(minimal_pe(section_names=('.UPX0', '.UPX1')))
            with self.assertRaises(SystemExit) as caught:
                convert.Program(packed)
            self.assertIn('packed with UPX', str(caught.exception))

    def test_catalog_consistency(self):
        self.assertFalse(convert.BRIDGED_LIBRARIES & set(convert.UNSUPPORTED_LIBRARIES))
        self.assertIn('d3d8', convert.BRIDGED_LIBRARIES)
        for library in ('opengl32', 'wininet', 'urlmon'):
            self.assertNotIn(library, convert.BRIDGED_LIBRARIES)
        missing = {what for _, what, _, state, *_ in survey.LIBRARIES if state == survey.MISSING}
        for what in ('D3DX10', 'OpenGL', 'web'):
            self.assertIn(what, missing)
        self.assertIn('d3d12', convert.BRIDGED_LIBRARIES)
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
            with open(os.path.join(folder, sibling), 'wb') as f:
                f.write(b'MZ')
        return survey.survey(path, self.have, self.kit)

    def findings(self, result, kind=None, what=None):
        return [f for f in result['found']
                if (kind is None or f['kind'] == kind) and (what is None or f['what'] == what)]

    def test_module_runtime_and_middleware_findings(self):
        with tempfile.TemporaryDirectory() as folder:
            result = self.survey_file(folder, imports=[
                ('msvcr90', ['malloc']), ('mkdll', ['Thing']), ('d3d8', ['Direct3DCreate8']),
                ('d3dx9_43', ['D3DXCreateTextureFromFileInMemory']), ('binkw32', ['BinkOpen']),
                ('mss32', ['AIL_startup']), ('physxcore', ['NxCreatePhysicsSDK']),
            ], siblings=('msvcr90.dll', 'mkdll.dll'))
            libraries = {f['what']: f for f in self.findings(result, 'library')}
            self.assertEqual(libraries['msvcr90.dll']['state'], survey.PART)
            self.assertIn('converted as a module', libraries['msvcr90.dll']['more'])
            self.assertEqual(libraries['mkdll.dll']['state'], survey.PART)
            self.assertIn('converted as a module', libraries['mkdll.dll']['more'])
            self.assertEqual([f['state'] for f in self.findings(result, 'graphics', 'Direct3D 8')], [survey.PART])
            self.assertTrue(self.findings(result, 'graphics', 'D3DX9'))
            self.assertTrue(self.findings(result, 'video', 'Bink video'))
            self.assertTrue(self.findings(result, 'sound', 'Miles Sound System'))
            self.assertTrue(self.findings(result, 'system', 'PhysX'))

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
            self.assertTrue(self.findings(result, 'sound', 'waveIn recording'))
            self.assertTrue(self.findings(result, 'video', 'MCI media commands'))
            self.assertTrue(self.findings(result, 'input', 'legacy joystick'))
            self.assertTrue(self.findings(result, 'input', 'raw input'))
            self.assertTrue(self.findings(result, 'system', 'registry'))
            self.assertTrue(self.findings(result, 'system', 'wide-character files and paths'))
            self.assertTrue(self.findings(result, 'system', 'shell folders'))

    def test_repack_and_dos_wrapper_findings(self):
        with tempfile.TemporaryDirectory() as folder:
            result = self.survey_file(folder, siblings=('Password.txt', 'Step 2 - Extract Setup.rar', 'Data_xe.bin'))
            self.assertTrue(self.findings(result, 'package', 'repack or installer wrapper'))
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


if __name__ == '__main__':
    unittest.main()
