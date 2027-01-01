#!/usr/bin/env python3
"""A program's own setjmp: longjmp comes back behind a call of it, into the middle of a function."""
import os, struct, sys, tempfile, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert', 'translate'), os.path.join(ROOT, 'tests', 'python')]
import capstone
import convert
import setjmp
from test_converter import minimal_pe
from test_tables import wide

START, SETJMP = 0x401000, 0x401080
SETJMPS = {
    # mov edx, [esp + 4]; mov [edx], ebp; then ebx, edi, esi and esp; mov eax, [esp]; mov [edx + 20], eax; sub eax, eax; ret
    "Microsoft's": '8b542404 892a 895a04 897a08 89720c 896210 8b0424 894214 2bc0 c3',
    # push ebp; mov ebp, esp; mov ecx, [ebp + 8]; ebx, esi, edi; mov eax, [ebp]; mov [ecx + 12], eax; lea eax, [ebp + 8]; mov [ecx + 16], eax; mov eax, [ebp + 4]; ...
    'one with a frame': '55 8bec 8b4d08 8919 897104 897908 8b4500 89410c 8d4508 894110 8b4504 894114 33c0 5d c3',
    # mov [eax], ebx; mov [eax + 4], ecx; esi, edi, ebp; pop [eax + 20]; mov [eax + 24], esp; push [eax + 20]; sub eax, eax; ret
    'one that gets the buffer in eax': '8918 894804 897008 89780c 896810 8f4014 896018 ff7014 2bc0 c3',
}
OTHERS = {
    # push ebp; mov ebp, esp; push ebx, esi, edi; mov eax, [ebp + 8]; mov [eax], ebx; ret
    'a function that keeps registers': '55 8bec 53 56 57 8b4508 8918 5f 5e 5b 5d c3',
    # mov eax, [esp + 4]; mov ecx, [esp + 8]; mov [eax], ecx; mov [eax + 4], ebx; mov [eax + 8], esi; mov [eax + 12], edi; ret
    'one that fills a structure': '8b442404 8b4c2408 8908 895804 897008 89780c c3',
}
# mov [rcx + 8], rbx; rbp, rsi, rdi, r12; lea rax, [rsp + 8]; mov [rcx], rax; mov rax, [rsp]; mov [rcx + 48], rax; xor eax, eax; ret
WIDE = '48895908 48896910 48897118 48897920 4c896128 488d442408 488901 488b0424 48894130 31c0 c3'
# mov rax, [rsp]; mov [rcx], rax; rdx, r8 and rbx behind it; ret
WIDE_OTHER = '488b0424 488901 48895108 4c894110 48895918 c3'


class OwnSetjmp(unittest.TestCase):
    def program(self, function):
        # sub esp, 64; push esp; call setjmp; test eax, eax; add esp, 68; ret
        code = b'\x83\xec\x40\x54\xe8' + struct.pack('<i', SETJMP - START - 9) + b'\x85\xc0\x83\xc4\x44\xc3'
        code = code.ljust(SETJMP - START, b'\xcc') + bytes.fromhex(function)
        with tempfile.TemporaryDirectory() as folder:
            path = os.path.join(folder, 'program.exe')
            with open(path, 'wb') as f: f.write(minimal_pe(code=code.ljust(0x200, b'\xcc')))
            p = convert.Program(path)
            p.find([])
            self.assertFalse(p.relocated)  # such a program does not say where its addresses are
            return p

    def test_the_place_behind_the_call_is_a_start(self):
        for what, function in SETJMPS.items():
            with self.subTest(what):
                p = self.program(function)
                self.assertIn(START + 9, p.starts)
                self.assertIn(START + 9, p.pointed)

    def test_other_functions_are_not_taken_for_one(self):
        for what, function in OTHERS.items():
            with self.subTest(what): self.assertEqual(self.program(function).starts, {START, SETJMP})

    def test_nothing_strange_stops_it(self):
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        md.detail = True
        for first in range(256):
            for second in range(256): setjmp.is_setjmp(md.disasm(bytes([first, second]) * 8, START, setjmp.MOST))

    def test_for_64_bits(self):
        for function, known in ((WIDE, True), (WIDE_OTHER, False)):
            # sub rsp, 88; lea rcx, [rsp + 32]; call setjmp; test eax, eax; add rsp, 88; ret
            code = (bytes.fromhex('4883ec58 488d4c2420 e8') + struct.pack('<i', 0x40 - 14) + bytes.fromhex('85c0 4883c458 c3')).ljust(0x40, b'\xcc')
            p = wide(code + bytes.fromhex(function))
            p.setjmps = {}
            self.assertIs(p.is_setjmp(p.translate(next(p.md.disasm(code[9:14], 0x1009)))), known)
            self.assertEqual(p.setjmps, {0x1040: known})


if __name__ == '__main__':
    unittest.main()
