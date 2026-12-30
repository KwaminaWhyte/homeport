#!/usr/bin/env python3
"""Random x87 code, translated with and without x87_cache.py, must leave the same numbers behind, bit for bit.
With --time it also says how long each takes."""
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert', 'translate'), os.path.join(ROOT, 'tests', 'python')]
import convert
import x87_cache
from x87_to_c import x87
from test_converter import minimal_pe

FUNCTIONS, SLOTS = 60, 32
TIMED = '--time' in sys.argv
PLAIN = [0xe0, 0xe1, 0xe4, 0xe5, 0xfa, 0xfc]  # chs abs tst xam sqrt rndint
CONSTANTS = [0xe8, 0xe9, 0xea, 0xeb, 0xec, 0xed, 0xee]


class Writer:
    """Machine code that never takes more from the x87 stack than it put there."""

    def __init__(self, seed):
        self.r, self.depth = random.Random(seed), 0

    def memory(self, op, group, size):
        at = self.r.randrange(SLOTS * 8 // size) * size
        return bytes([op, 0x80 | group << 3 | 3]) + struct.pack('<I', at)  # [ebx + at]

    def step(self, low):
        """One instruction that leaves at least low numbers on the stack."""
        r, d = self.r, self.depth
        kinds = []
        if d < 7:
            kinds += ['load'] * (6 if d < 3 else 2) + ['constant']
        if d < 7 and d:
            kinds += ['copy']
        if d:
            kinds += ['memory'] * 4 + ['plain', 'store', 'compare_memory', 'status', 'environment', 'control', 'divide', 'save']
        if d > 1:
            kinds += ['registers'] * 4 + ['exchange'] * 3 + ['compare', 'flags', 'move', 'patan']
        if d > low:
            kinds += ['pop_store'] * 2
        if d > max(low, 1):
            kinds += ['pop_arithmetic'] * 4 + ['pop_compare']
        kind = r.choice(kinds)
        other = r.randrange(1, d) if d > 1 else 0
        arithmetic = r.choice([0, 1, 4, 5, 6, 7])
        if kind == 'load':
            self.depth += 1
            return self.memory(*r.choice([(0xd9, 0, 4), (0xdd, 0, 8), (0xdb, 0, 4), (0xdf, 0, 2), (0xdf, 5, 8)]))
        if kind == 'constant':
            self.depth += 1
            return bytes([0xd9, r.choice(CONSTANTS)])
        if kind == 'copy':
            self.depth += 1
            return bytes([0xd9, 0xc0 + r.randrange(d)])
        if kind == 'memory':
            return self.memory(*r.choice([(0xd8, arithmetic, 4), (0xdc, arithmetic, 8), (0xda, arithmetic, 4), (0xde, arithmetic, 2)]))
        if kind == 'plain':
            return bytes([0xd9, r.choice(PLAIN)])
        if kind == 'store':
            return self.memory(*r.choice([(0xd9, 2, 4), (0xdd, 2, 8), (0xdb, 2, 4), (0xdf, 2, 2)]))
        if kind == 'compare_memory':
            return self.memory(*r.choice([(0xd8, 2, 4), (0xdc, 2, 8)]))
        if kind == 'status':
            return b'\xdf\xe0' + b'\x01\xc6'  # fnstsw ax; add esi, eax
        if kind == 'environment':
            return self.memory(0xd9, 7, 2)  # fnstcw
        if kind == 'control':  # fldcw from a slot the harness keeps a control word in
            return bytes([0xd9, 0x80 | 5 << 3 | 3]) + struct.pack('<I', SLOTS * 8 + 2 * r.randrange(4))
        if kind == 'save':  # fnsave and frstor, sometimes with an fld1 on the fresh stack between them
            at = struct.pack('<I', SLOTS * 8 + 8)
            return b'\xdd\xb3' + at + r.choice([b'', b'\xd9\xe8']) + b'\xdd\xa3' + at
        if kind == 'divide':
            return b'\x31\xd2\xb9\x07\x00\x00\x00\xf7\xf1'  # xor edx,edx; mov ecx,7; div ecx
        if kind == 'registers':
            return bytes([r.choice([0xd8, 0xdc]), 0xc0 | arithmetic << 3 | other])
        if kind == 'exchange':
            return bytes([0xd9, 0xc8 + other])
        if kind == 'compare':
            return bytes([0xd8, 0xd0 + other])
        if kind == 'flags':
            return bytes([0xdb, 0xf0 + other]) + bytes([r.choice([0xda, 0xdb]), 0xc0 + 8 * r.randrange(4) + other])  # fcomi, fcmovcc
        if kind == 'move':
            return bytes([0xdd, 0xd0 + other])
        self.depth -= 1
        if kind == 'patan':
            if d <= max(low, 1):
                self.depth += 1
                return b'\xd9\xe0'
            return b'\xd9\xf3'
        if kind == 'pop_store':
            return self.memory(*r.choice([(0xd9, 3, 4), (0xdd, 3, 8), (0xdb, 3, 4), (0xdf, 7, 8), (0xdb, 1, 4), (0xdd, 1, 8)]))
        if kind == 'pop_arithmetic':
            return bytes([0xde, 0xc0 | arithmetic << 3 | other])
        return bytes([0xd8, 0xd8 + other])

    def level(self, count):
        """Instructions that end as deep as they started, so a jump may leave them out or repeat them."""
        start, out = self.depth, b''
        for _ in range(count):
            out += self.step(start)
        while self.depth > start:
            out += b'\xde\xc1' if self.depth > max(start, 1) else b'\xdd\xd8'
            self.depth -= 1
        return out

    def function(self):
        out = b''
        for _ in range(self.r.randrange(3, 9)):
            kind = self.r.randrange(4)
            if kind < 2:
                for _ in range(self.r.randrange(2, 14)):
                    out += self.step(0)
            elif kind == 2:
                body = self.level(self.r.randrange(1, 8))
                out += b'\xd9\xee\xdf\xf1' if self.depth and self.depth < 8 else b'\x39\xf0'  # fldz; fcomip st1, or cmp eax, esi
                out += bytes([0x0f, self.r.choice([0x82, 0x83, 0x84, 0x85, 0x86, 0x87])]) + struct.pack('<i', len(body)) + body
            else:
                body = self.level(self.r.randrange(1, 8)) + b'\x4f'  # dec edi
                out += b'\xbf\x03\x00\x00\x00' + body + b'\x0f\x85' + struct.pack('<i', -len(body) - 6)
        return out + b'\xc3'


HARNESS = r'''
#include "guest.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
typedef void Run(Cpu *c);
extern Run *const plain[], *const cached[];
extern const int depths[], count;
void call_guest(Cpu *c, uint32_t a) { (void)c; printf("call %x\n", a); exit(2); }
void missing(Cpu *c, uint32_t a) { (void)c; printf("missing %x\n", a); exit(2); }
void unsupported(uint32_t a, const char *what) { printf("unsupported %x %s\n", a, what); exit(2); }
void guest_resume(Cpu *c, uint32_t e, uint32_t r, uint32_t s) { (void)c, (void)e, (void)r, (void)s; }
void guest_slice(Cpu *c) { c->budget = 1 << 30; }
void guest_fault(Cpu *c, uint32_t code) { (void)c; printf("fault %x\n", code); exit(2); }
static uint64_t seed = 88172645463325252u;
static uint32_t any(void) { seed ^= seed << 13, seed ^= seed >> 7, seed ^= seed << 17; return (uint32_t)(seed >> 16); }
enum { DATA = 0x20000, STACK = 0x30000, BYTES = SLOTS * 8 + 8 + 108 };
static void fill(uint8_t *data, Cpu *c, int round)
{
    static const uint16_t words[] = {0x27f, 0x7f, 0xe7f, 0x37f, 0x67f};
    for (int i = 0; i < SLOTS; ++i) {
        float f[2] = {(float)((int)any() % 100000) / 257.0f, (float)((int)any() % 100) / 3.0f};
        double g = (double)(int)any() / 1021.0;
        if (any() % 9 == 0) g = any() % 2 ? NAN : INFINITY;
        if (any() & 1) memcpy(data + i * 8, f, 8); else memcpy(data + i * 8, &g, 8);
    }
    for (int i = 0; i < 4; ++i) memcpy(data + SLOTS * 8 + 2 * i, &words[any() % 5], 2);
    memset(data + SLOTS * 8 + 8, 0, 108);
    memset(c, 0, sizeof *c);
    c->ebx = DATA, c->esp = STACK, c->ebp = STACK + 64, c->eax = any(), c->esi = any(), c->budget = 1 << 30;
    c->top = any() & 7, c->fcw = words[round % 5];
}
static void run(Run *f, Cpu *c, uint8_t *data)
{
    memcpy(&M8(DATA), data, BYTES);
    f(c);
    memcpy(data, &M8(DATA), BYTES);
}
/* A NaN's sign and payload are not promised by C, so all NaNs count as one. */
static int same_number(double a, double b) { return (isnan(a) && isnan(b)) || !memcmp(&a, &b, 8); }
int main(int argc, char **argv)
{
    (void)argv;
    if (mmap(GUEST_MEMORY + 0x10000, 0x30000, PROT_READ | PROT_WRITE, MAP_FIXED | MAP_PRIVATE | MAP_ANON, -1, 0) == MAP_FAILED) return puts("no memory"), 2;
    int wrong = 0;
    for (int f = 0; f < count; ++f) for (int round = 0; round < 200; ++round) {
        Cpu a, b;
        uint8_t before[BYTES], x[BYTES], y[BYTES];
        fill(before, &a, round);
        b = a, memcpy(x, before, BYTES), memcpy(y, before, BYTES);
        run(plain[f], &a, x), run(cached[f], &b, y);
        int bad = a.top != b.top || a.fsw != b.fsw || a.fcw != b.fcw || memcmp(&a, &b, offsetof(Cpu, top));
        for (int i = 0; i < depths[f]; ++i) bad |= !same_number(a.st[(a.top + i) & 7], b.st[(b.top + i) & 7]);
        for (int i = 0; i < BYTES - 108; i += 4) {  /* fnsave also writes numbers that are popped, and nobody promises those */
            float p, q;
            memcpy(&p, x + i, 4), memcpy(&q, y + i, 4);
            bad |= memcmp(&p, &q, 4) && !(isnan(p) && isnan(q));
        }
        if (bad && wrong++ < 5) printf("function %d round %d: differs (top %u %u, fsw %x %x)\n", f, round, a.top, b.top, a.fsw, b.fsw);
    }
    printf("%d functions, %d runs, %d differ\n", count, count * 200, wrong);
    if (argc > 1) for (int which = 0; which < 2; ++which) {
        Cpu c;
        uint8_t data[BYTES];
        struct timespec from, to;
        clock_gettime(CLOCK_MONOTONIC, &from);
        for (int round = 0; round < 20000; ++round) for (int f = 0; f < count; ++f) {
            if (!(round & 1023)) fill(data, &c, 0), c.fcw = 0x27f, memcpy(&M8(DATA), data, BYTES);
            c.esp = STACK, c.ebx = DATA, c.top = 0;
            (which ? cached : plain)[f](&c);
        }
        clock_gettime(CLOCK_MONOTONIC, &to);
        printf("%s %.0f ms\n", which ? "cached" : "plain", (double)(to.tv_sec - from.tv_sec) * 1e3 + (double)(to.tv_nsec - from.tv_nsec) / 1e6);
    }
    return wrong != 0;
}
'''


class X87Cache(unittest.TestCase):
    def test_same_numbers(self):
        writers = [Writer(seed) for seed in range(FUNCTIONS)]
        code, at = b'', []
        for writer in writers:
            at.append(0x401000 + len(code))
            code += writer.function()
            code += b'\xcc' * (-len(code) % 16)
        with tempfile.TemporaryDirectory() as folder:
            exe = os.path.join(folder, 'x87.exe')
            with open(exe, 'wb') as f:
                f.write(minimal_pe())
            program = convert.Program(exe)
            program.image = bytearray(0x1000) + code + b'\xcc' * 16  # more code than the small file has room for
            program.code = [(0x401000, 0x401000 + len(code))]
            program.find(at)
            compiler = shutil.which('clang') or shutil.which('cc')
            for name, cached in (('plain', False), ('cached', True)):
                self.write(folder, program, name, at, cached)
            with open(os.path.join(folder, 'main.c'), 'w') as f:
                f.write(HARNESS + f'const int count={len(at)}, depths[]={{{",".join(str(w.depth) for w in writers)}}};\n')
            with open(os.path.join(ROOT, 'convert', 'runtime', 'processor.c')) as f:
                helpers = re.sub(r'uint64_t guest_ticks\(void\)\n\{.*?\n\}', 'uint64_t guest_ticks(void) { return 0; }', f.read(), flags=re.S)
            with open(os.path.join(folder, 'helpers.c'), 'w') as f:
                f.write(helpers.replace('#include <windows.h>', ''))
            files = [os.path.join(folder, n + '.c') for n in ('main', 'plain', 'cached', 'helpers')]
            program_path = os.path.join(folder, 'x87')
            subprocess.run([compiler, '-O2', '-w', '-ffp-contract=off', f'-DSLOTS={SLOTS}', '-I', os.path.join(ROOT, 'convert', 'runtime'),
                            *files, '-o', program_path, '-lm'], check=True)
            result = subprocess.run([program_path] + ['time'] * TIMED, capture_output=True, text=True)
            if TIMED or result.returncode:
                print(result.stdout, result.stderr)
            self.assertEqual(result.returncode, 0)

    def write(self, folder, program, name, at, cached):
        kept = x87_cache.Cache.rewrite
        if not cached:
            x87_cache.Cache.rewrite = lambda self, text: text
        try:
            problems, out = [], ['#include "guest.h"']
            for start in at:
                out += convert.write_function(program, start, problems)
        finally:
            x87_cache.Cache.rewrite = kept
        self.assertEqual(problems, [])
        text = '\n'.join(out)
        self.assertEqual('double x0' in text, cached)
        text = text.replace('void sub_', f'static void {name}_sub_')
        with open(os.path.join(folder, name + '.c'), 'w') as f:
            f.write(text + f'\nvoid (*const {name}[])(Cpu *)={{{",".join(f"{name}_sub_{a:08x}" for a in at)}}};\n')


class OldProcessors(unittest.TestCase):
    def test_what_later_ones_pass_over(self):
        for code in (b'\xdb\xe0', b'\xdb\xe1', b'\xdb\xe4'):  # feni, fdisi, fsetpm
            self.assertEqual(x87(code, None), '')
        self.assertIsNone(x87(b'\xdb\xe5', None))


if __name__ == '__main__':
    unittest.main(argv=[a for a in sys.argv if a != '--time'])
