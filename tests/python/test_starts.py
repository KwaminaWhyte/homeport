#!/usr/bin/env python3
"""Which addresses the converter takes for the start of a function, when they are pointed at and jumped to."""
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_converter import RET, convert, mov_eax, write_fixture

BASE = 0x10001000


def program(**bodies):
    """Functions of 16 bytes each. A body is a list of bytes, ('push', name), ('call', name), ('jmp', name), ('switch', name): of a table by that name."""
    places = {name: BASE + 16 * i for i, name in enumerate(bodies)}
    text = bytearray()
    for name, parts in bodies.items():
        body = b''
        for part in parts:
            if isinstance(part, bytes): body += part
            elif part[0] == 'push': body += b'\x68' + struct.pack('<I', places[part[1]])
            elif part[0] == 'word': body += struct.pack('<I', places[part[1]])
            elif part[0] == 'switch': body += b'\xff\x24\x85' + struct.pack('<I', places[part[1]])
            else: body += {'call': b'\xe8', 'jmp': b'\xe9'}[part[0]] + struct.pack('<i', places[part[1]] - (places[name] + len(body) + 5))
        assert len(body) <= 16, name
        text += body.ljust(16, b'\xcc')
    with tempfile.TemporaryDirectory() as folder:
        p = convert.Program(write_fixture(folder, 'starts.dll', code=bytes(text.ljust(0x200, b'\xcc'))))
        p.find({places['first']})
    return {name for name, at in places.items() if at in p.functions}, p, places


class StartTests(unittest.TestCase):
    def test_a_pointer_to_where_another_function_ends(self):
        # as Visual C++ has them: the clean-up of an exception ends in a jump to the function that an array's destructor is given
        found, p, places = program(first=[('push', 'given'), ('call', 'ends'), RET], ends=[('jmp', 'given')], given=[mov_eax(1)])
        self.assertEqual(found, {'first', 'ends', 'given'})
        self.assertNotIn(places['given'], p.functions[places['ends']])

    def test_one_that_is_only_jumped_to(self):
        found, p, places = program(first=[('call', 'ends'), RET], ends=[('jmp', 'behind')], behind=[mov_eax(1)])
        self.assertEqual(found, {'first', 'ends'})
        self.assertIn(places['behind'], p.functions[places['ends']])

    def test_the_middle_of_a_function(self):
        # a loop that is run into, with a number somewhere that looks like its address
        nops = b'\x90' * 11
        found, p, places = program(first=[('push', 'loop'), ('call', 'before'), RET], before=[mov_eax(9)[:5], nops], loop=[b'\x48\x75\xfd', RET])
        self.assertEqual(found, {'first', 'before'})
        self.assertIn(places['loop'], p.functions[places['before']])

    def test_one_that_is_not_where_functions_start(self):
        found, p, places = program(first=[('push', 'given'), ('call', 'ends'), RET], ends=[b'\xeb\x01', b'\xcc', mov_eax(3)], given=[RET])
        self.assertEqual(found, {'first', 'ends', 'given'})  # reached by nobody else: a pointer is enough
        body = p.functions[places['ends']]
        self.assertIn(places['ends'] + 3, body)
        self.assertFalse(p.stands_alone(places['ends'] + 3, set()))

    def test_a_place_of_a_switch(self):
        found, p, places = program(first=[('push', 'one'), ('call', 'chooses'), RET], chooses=[('switch', 'table')], table=[('word', 'one'), ('word', 'two')],
                                   one=[mov_eax(1)], two=[mov_eax(2)])
        self.assertEqual(found, {'first', 'chooses'})
        self.assertIn(places['one'], p.functions[places['chooses']])

    def test_a_table_of_the_file_format(self):
        # in a large program a number that counts from its start can look like an address of its code
        nops = b'\x90' * 11
        _, p, places = program(first=[('push', 'loop'), RET], loop=[nops], table=[('word', 'loop')])
        p.relocated = set()
        for s in p.pe.sections: s.Characteristics &= ~0x20000000
        self.assertIn(places['loop'], p.data_pointers())
        p.pe.OPTIONAL_HEADER.DATA_DIRECTORY[1].VirtualAddress, p.pe.OPTIONAL_HEADER.DATA_DIRECTORY[1].Size = places['table'] - p.base, 16
        self.assertNotIn(places['loop'], list(p.data_pointers()))


if __name__ == '__main__':
    unittest.main()
