#!/usr/bin/env python3
"""The bridge's COM tables name each interface's methods in the order of its header."""
import glob
import os
import re
import sys
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert', 'translate')]
from xaudio2_headers import xaudio2_headers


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
        'kit/include_d3d9/d3dx9core.h',
        'kit/include_d3d9/d3dx9draw.h',
        'kit/include_d3d9/d3dx9effect.h',
        'kit/include_d3d9/d3dx9shader.h',
        'kit/include_d3d9/d3dx9mesh.h',
        'kit/include_d3d9/d3dx9anim.h',
        'kit/include_d3d9/d3dx9xof.h',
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
                if interface.startswith('ID3DX') and expected[0] != 'QueryInterface':  # the header has them from IUnknown
                    expected = ['QueryInterface', 'AddRef', 'Release'] + expected
                if methods != expected:
                    errors.append(f'{interface}: bridge rows {methods[:8]}... ({len(methods)}) != header {expected[:8]}... ({len(expected)})')
            elif interface in prefixes:
                base = headers.get(prefixes[interface])
                if base and methods[:len(base)] != base:
                    errors.append(f'{interface}: bridge rows do not start with {prefixes[interface]} in header order')
        self.assertFalse(errors, '\n'.join(errors))

    MICROSOFT = os.path.join(ROOT, 'kit', 'third_party', 'd3d12', 'upstream', 'directx-headers', 'include', 'directx', 'd3d12shader.h')

    @unittest.skipUnless(os.path.exists(MICROSOFT), "Microsoft's DirectX-Headers are not fetched")
    def test_reflection_tables_match_microsofts_header(self):
        """Direct3D 11 and 12 have the same reflection functions in the same order. Microsoft's header for 12 is free (MIT); the one for 11 is not here."""
        with open(self.MICROSOFT, encoding='utf-8') as source:
            text = _strip_c_comments(source.read())
        wanted = {name: re.findall(r'STDMETHOD(?:_\s*\([^,]+,\s*|\s*\(\s*)(\w+)\s*\)', body)
                  for name, body in re.findall(r'DECLARE_INTERFACE_?\(ID3D12(ShaderReflection\w*)[^)]*\)\s*\{(.*?)\n\};', text, flags=re.S)}
        self.assertEqual({name: len(methods) for name, methods in wanted.items()},
                         {'ShaderReflectionType': 11, 'ShaderReflectionVariable': 4, 'ShaderReflectionConstantBuffer': 3, 'ShaderReflection': 22})
        rows = {name: [entry[0] for entry in entries] for name, entries in bridge_interface_rows().items()}
        for name, methods in wanted.items():
            self.assertEqual(rows['ID3D11' + name], methods)
        # Those of Direct3D 10 are older: they have the first functions of these. What version 10.1 put behind them is in no free header.
        for name, count in (('ShaderReflectionType', 4), ('ShaderReflectionVariable', 2), ('ShaderReflectionConstantBuffer', 3)):
            self.assertEqual(rows['ID3D10' + name], wanted[name][:count])
        self.assertEqual(rows['ID3D10ShaderReflection1'][:9], wanted['ShaderReflection'][:9])
        # The 64-bit bridge has classes of its own, and lists beside them.
        with open(os.path.join(ROOT, 'convert', 'bridge64', 'bridge64_compiler.cpp'), encoding='utf-8') as source:
            text = _strip_c_comments(source.read())
        for own, name, count in (('ReflectedType', 'ShaderReflectionType', 11), ('ReflectedVariable', 'ShaderReflectionVariable', 4), ('ReflectedBuffer', 'ShaderReflectionConstantBuffer', 3),
                                 ('KitReflection', 'ShaderReflection', 22), ('KitReflection10', 'ShaderReflection', 9)):
            methods = wanted[name][:count]
            table = re.search(r'INTERFACE64\(' + own + r',.*?\)\)\n', text, flags=re.S).group(0)
            listed = (['QueryInterface', 'AddRef', 'Release'] if 'UNKNOWN64' in table else []) + re.findall(r'\bMETHOD64\(' + own + r',\s*(\w+)\)', table)
            self.assertEqual(listed, methods, own)
            body = re.search(r'struct ' + own + r'\b[^{;]*\{(.*?)\n\};', text, flags=re.S).group(1)
            declared = re.findall(r'^\s*virtual\b[^(\n]*?(\w+)\(', body, flags=re.M)
            self.assertEqual(declared, [method for method in methods if method not in ('QueryInterface', 'AddRef', 'Release')] if 'IUnknown' in table or 'UNKNOWN64' in table else methods, own)


if __name__ == '__main__':
    unittest.main()
