#!/usr/bin/env python3
"""Which registers a converted 32-bit function loads and stores. tests/windows/fuzz.py runs every instruction as a function of its
own and compares all registers afterwards, so it finds one that is changed and not stored."""
import os, re, sys, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'convert', 'translate')]
from registers32 import R32, register_lines, registers


class Registers(unittest.TestCase):
    def check(self, text, used, changed):
        self.assertEqual(registers(text), ([n for n in R32 if n in {'esp', *used.split()}], [n for n in R32 if n in {'esp', *changed.split()}]))

    def test_read_and_changed(self):
        self.check('eax=ebx;', 'eax ebx', 'eax')
        self.check('if(eax==ebx) goto L_1; SUB(32,ecx,0x1u);', 'eax ebx ecx', '')
        self.check('{ uint32_t v; POP(v); esi=v; } SET16(edi, M16(edx));', 'esi edi edx', 'esi edi')
        self.check('M32((uint32_t)(ebp+0x4u))=eax; edi+=df?-4:4; --ecx;', 'ebp eax edi ecx df', 'edi ecx')

    def test_macros_that_do_not_name_theirs(self):
        self.check('MUL32(ecx);', 'eax ecx edx', 'eax edx')
        self.check('IDIV8(M8(esi));', 'eax edx esi', 'eax edx')
        self.check('RDTSC();', 'eax edx', 'eax edx')
        self.check('CPUID();', 'eax ebx ecx edx', 'eax ebx ecx edx')
        self.check('PUSH(FLAGS);', 'df', '')
        self.check('guest_other(&edi);', 'edi', 'edi')

    def test_every_hidden_register_is_known(self):
        """A new macro of guest.h that touches a register it is not given has to be listed."""
        with open(f'{ROOT}/convert/runtime/guest.h') as f: text = re.sub(r'/\*.*?\*/', '', f.read().replace('\\\n', ' '), flags=re.S)
        for name, given, body in re.findall(r'^#define (\w+)\(([^)]*)\)(.*)', text, re.M):
            found = set(re.findall(r'(?<![>.\w])(e(?:[abcd]x|[sd]i|bp)|df)\b', body)) - set(given.split(', '))
            if name.startswith(('LOAD', 'SAVE')) or name == 'ENTRY': continue
            self.assertLessEqual(found, set(registers(f'{name}();')[0]), name)

    def test_lines(self):
        lines = register_lines(['ENTRY(0, 0, 0);', 'eax=M32(ecx);', 'RETURN(0);'])
        self.assertIn('#define LOAD_REGISTERS (eax=c->eax, ecx=c->ecx, esp=c->esp)', lines)
        self.assertIn('#define SAVE_REGISTERS (c->eax=eax, c->esp=esp)', lines)


if __name__ == '__main__':
    unittest.main()
