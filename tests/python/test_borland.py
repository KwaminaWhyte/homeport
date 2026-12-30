#!/usr/bin/env python3
"""Programs of Delphi and C++Builder: the code that only an exception handler or a class leads to is found, and the data that
these compilers keep between their functions is not taken for code. All of it is written by hand here."""
import os, re, struct, sys, tempfile, unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..', '..', 'convert'), os.path.join(HERE, '..', '..', 'convert', 'translate')]
import convert
from borland import Borland
from test_converter import minimal_pe

BASE = 0x401000
SELF = 76                       # Delphi 3 to 2007
RET = b'\xc3'
SET_UP = '33c0 55 68 {handler} 64ff30 648920'       # xor eax, eax; push ebp; push handler; push fs:[eax]; mov fs:[eax], esp
TAKE_AWAY = '33c0 5a 59 59 648910'                  # xor eax, eax; pop edx; pop ecx; pop ecx; mov fs:[eax], edx


def assemble(*parts):
    """Bytes, hexadecimal digits with {label} for an address and {>label} for the distance to it, or 'label:'. Gives the
    code and where each label is."""
    parts = [part.replace(' ', '') if isinstance(part, str) else part for part in parts]
    places, at = {}, BASE
    for part in parts:
        if isinstance(part, str) and part.endswith(':'): places[part[:-1]] = at
        else: at += len(part if isinstance(part, bytes) else bytes.fromhex(re.sub(r'\{.*?\}', '0' * 8, part)))
    out = bytearray()
    for part in parts:
        if isinstance(part, bytes): out += part
        elif not part.endswith(':'):
            for piece in re.split(r'(\{.*?\})', part):
                if piece.startswith('{>'): out += struct.pack('<i', places[piece[2:-1]] - (BASE + len(out) + 4))
                elif piece.startswith('{'): out += struct.pack('<I', places[piece[1:-1]])
                else: out += bytes.fromhex(piece)
    return bytes(out), places


def name(text): return bytes([len(text)]) + text


def a_class(label, methods, tables=(), parent='00000000'):
    """The entries before a class's address, its virtual methods and its name. tables: labels by their place among the entries."""
    entries = ['{' + label + '}'] + ['{' + tables[i] + '}' if i in tables else '00000000' for i in range(1, 8)]
    entries += ['{' + label + '_name}', '08000000', parent] + ['{plain}'] * (SELF // 4 - 11)
    return entries + [label + ':'] + ['{' + m + '}' for m in methods] + [label + '_name:', name(b'TThing')]


class Finding(unittest.TestCase):
    def program(self, *parts, extra=(), **options):
        code, self.places = assemble(*parts)
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        path = os.path.join(folder.name, 'game.exe')
        with open(path, 'wb') as f: f.write(minimal_pe(code=code.ljust(0x200, b'\xcc'), **options))
        self.p = convert.Program(path)
        self.p.find([self.places[label] for label in extra])
        return self.p

    def found(self, *labels):
        for label in labels: self.assertIn(self.places[label], self.p.starts, label)

    def left(self, *labels):
        for label in labels: self.assertNotIn(self.places[label], self.p.starts, label)

    def test_finally(self):
        self.program(SET_UP, '90', TAKE_AWAY, '68 {after}', 'body:', '90', RET, 'handler:', 'e9 {>library}', 'behind:', 'eb f3', 'after:', '5d', RET,
                     'library:', '31c0', RET)
        self.found('after', 'behind')

    def test_the_last_finally(self):
        """After it the program ends itself, so what follows looks like no code."""
        self.program(SET_UP, '90', TAKE_AWAY, '68 {after}', 'body:', '90', RET, 'handler:', 'e9 {>library}', 'behind:', 'eb f3', 'after:', 'e8 {>library}', b'\0' * 64,
                     'library:', '31c0', RET)
        self.found('after', 'behind')

    def test_except(self):
        self.program(SET_UP, '90', TAKE_AWAY, 'eb 0b', 'handler:', 'e9 {>library}', 'behind:', '90 e8 {>library}', '5d', RET, 'library:', '31c0', RET)
        self.found('behind')

    def test_except_on_a_class(self):
        self.program(SET_UP, '90', TAKE_AWAY, '5d', RET, 'handler:', 'e9 {>library}', 'list:', '02000000 {thing} {first} 00000000 {other}',
                     'first:', '40', RET, 'other:', '48', RET, 'library:', '31c0', RET, 'plain:', RET, b'\0' * 3, *a_class('thing', ['plain']))
        self.found('first', 'other')
        self.left('list', 'thing')
        self.assertFalse([a for a, body in self.p.functions.items() if None in body.values()])

    def test_after_an_except(self):
        """Its last call goes on behind itself with the stack of the function around it."""
        self.program(SET_UP, '90', TAKE_AWAY, 'eb 0b', 'handler:', 'e9 {>library}', 'behind:', '90 e8 {>done}', 'after:', '5d', RET, 'library:', '31c0', RET,
                     'done:', '5a 8b64242c 31c0 59 648908 58 5d e8 {>library}', 'inside:', 'ffe2')
        self.found('behind', 'after', 'inside')

    def test_a_handler_that_is_not_pushed(self):
        self.program(SET_UP, '90', TAKE_AWAY, RET, 'handler:', 'e9 {>library}', 'behind:', '90', RET, 'library:', '31c0', RET,
                     'make:', 'c74104 {other} 64890a', RET, 'other:', 'e9 {>library}', 'too:', '8b44242c', RET, 'stub:', 'e9 {>make}', 'data:', '8b44242c', RET, extra=['make', 'stub'])
        self.found('behind', 'too')
        self.left('data')

    def test_a_list_that_is_none(self):
        """What looks like a count, but whose pairs lead nowhere, is the code behind the handler."""
        self.program(SET_UP, '90', TAKE_AWAY, '5d', RET, 'handler:', 'e9 {>library}', 'behind:', '01c0 0000 90', RET, 'library:', '31c0', RET)
        self.found('behind')

    def test_other_compilers(self):
        """Microsoft's handlers are pushed the same way, but begin otherwise: nothing changes for them."""
        self.program('55 8bec 6aff 68 {handler} 64a100000000 50 64892500000000', '5d', RET, 'handler:', 'b8 {data} e9 {>library}', 'behind:', '90', RET,
                     'library:', '31c0', RET, 'data:', '2005931900000000')
        self.assertFalse(Borland(self.p).found)
        self.left('behind')

    def test_classes(self):
        dynamic = ['dynamic:', '0200 0100 feff {on_click} 00000000']
        published = ['published:', '0100 0c00 {save}', name(b'Save!')]
        self.program('b8 {thing} b8 {dynamic} b8 {text}', RET, b'\x90' * 2, 'plain:', RET, 'make:', '40', RET, 'draw:', '48', RET, 'on_click:', '41', RET, 'save:', '49', RET, b'\0',
                     *a_class('thing', ['make', 'draw'], {6: 'published', 7: 'dynamic'}), *published, *dynamic,
                     'ffffffff 05000000', 'text:', b'PUSH!\0')
        self.found('make', 'draw', 'on_click', 'save', 'plain')
        self.left('thing', 'dynamic', 'published', 'text')

    def test_a_table_right_behind_its_jump(self):
        """The bytes of the jump that name the table are no entry of it."""
        self.program('83f802 7713 ff2485 {table}', 'table:', '{one} {two} {three}', 'one:', '40', RET, 'two:', '41', RET, 'three:', '42', RET)
        entry = self.p.functions[BASE]
        self.assertTrue({self.places[n] for n in ('one', 'two', 'three')} <= entry.keys())
        self.assertNotIn(self.places['table'], entry)

    def test_rtlunwind_with_the_return_address_for_an_argument(self):
        slot = 0x402030  # where minimal_pe puts the address of the first call
        self.program('55 8bec 53 56 57 55 6a00 ff750c e8 {>piece} eb 08', 'piece:', 'ff7508 e8 {>thunk}', 'after:', '5d 5f 5e 5b 5d', RET,
                     'all:', '55 8bec 6a00 6a00 6a00 ff7508 e8 {>thunk}', 'there:', '5d', RET, 'thunk:', b'\xff\x25' + struct.pack('<I', slot),
                     imports=[('KERNEL32.dll', ['RtlUnwind'])], extra=['all'])
        self.assertEqual({hex(k): v for k, v in self.p.imports.items()}, {hex(slot): ('KERNEL32', 'RtlUnwind')})
        self.found('piece', 'after')
        self.left('there')

    def test_the_list_of_units(self):
        self.program('b8 {units} 90', RET, b'\x90', 'units:', '02000000 {pairs}', 'pairs:', '{start_one} {end_one} {start_two} 00000000',
                     SET_UP, TAKE_AWAY, RET, 'handler:', 'e9 {>start_one}', 'behind:', '90', RET,
                     'start_one:', '40', RET, 'end_one:', '41', RET, 'start_two:', '42', RET)
        self.found('start_one', 'end_one', 'start_two')
        self.left('units', 'pairs')


if __name__ == '__main__':
    unittest.main()
