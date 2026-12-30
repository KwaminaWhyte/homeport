#!/usr/bin/env python3
"""Random programs of functions that call, jump and return to each other, and read flags on the other side, must leave the same
registers and memory behind with flags.py as when every flag is stored. Also: flags.py knows every macro that touches a flag."""
import os, random, re, shutil, struct, subprocess, sys, tempfile, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'convert'), os.path.join(ROOT, 'convert', 'translate'), os.path.join(ROOT, 'tests', 'python')]
import convert, flags
from test_converter import minimal_pe

PROGRAMS, FUNCTIONS, ROOM, START = 240, 6, 0x200, 0x401000
USED = [0, 1, 2, 6, 7]  # eax ecx edx esi edi; ebx points to the data


class Writer:
    """One program. A function calls only later ones, so it ends. Few kinds of reader in each, or every flag would be read."""

    def __init__(self, seed):
        r = self.r = random.Random(seed)
        self.conditions = r.sample(range(16), r.choice([1, 1, 2, 4]))
        self.readers = r.sample(['carry', 'rotate', 'lahf', 'pushf', 'cmc'], r.choice([0, 0, 1, 2]))
        self.pointed = set()
        self.calls = r.choice([['direct'], ['pointer'], ['windows'], ['direct', 'windows'], ['direct', 'pointer', 'windows']])
        self.ends = r.sample(['return', 'jump', 'pointer', 'by return'], r.randrange(1, 5))
        self.code = b''.join(self.function(i).ljust(ROOM, b'\xcc') for i in range(FUNCTIONS))

    def two(self): return 0xc0 | self.r.choice(USED) << 3 | self.r.choice(USED)

    def step(self):
        r = self.r
        kind = r.choice(['move'] * 4 + ['set', 'compare', 'count', 'shift', 'multiply', 'bit', 'condition', 'condition', 'store'] + self.readers)
        if kind == 'move': return bytes([0x8b, self.two()])
        if kind == 'set': return bytes([r.choice([0x01, 0x29, 0x21, 0x31, 0x09]), self.two()])
        if kind == 'compare': return bytes([r.choice([0x39, 0x85]), self.two()])
        if kind == 'count': return bytes([r.choice([0x40, 0x48]) + r.choice(USED)])
        if kind == 'shift':
            place = 0xc0 | r.choice([0, 1, 4, 5, 7]) << 3 | r.choice(USED)
            return bytes([0xd3, place]) if r.random() < .5 else bytes([0xc1, place, r.choice([0, 1, 5, 31])])
        if kind == 'multiply': return bytes([0x0f, 0xaf, self.two()])
        if kind == 'bit': return bytes([0x0f, r.choice([0xa3, 0xbc]), self.two()])
        if kind == 'condition':
            set_it = r.random() < .5
            return bytes([0x0f, (0x90 if set_it else 0x40) | r.choice(self.conditions), 0xc0 | r.choice([0, 1, 2]) if set_it else self.two()])
        if kind == 'store': return bytes([0x89, 0x43 | r.choice(USED) << 3, r.randrange(16) * 4])  # mov [ebx + n], register
        if kind == 'carry': return bytes([r.choice([0x11, 0x19]), self.two()])
        if kind == 'rotate': return bytes([0xd1, 0xc0 | r.choice([2, 3]) << 3 | r.choice(USED)])
        return {'lahf': b'\x9f', 'pushf': b'\x9c' + bytes([0x58 + r.choice(USED)]), 'cmc': b'\xf5'}[kind]

    def go(self, op, after, here):
        """e8 or e9 to a later function."""
        return bytes([op]) + struct.pack('<i', START + ROOM * after - (START + here + 5))

    def function(self, i):
        r, out, later = self.r, b'', range(i + 1, FUNCTIONS)
        for _ in range(r.randrange(2, 9)):
            here, kind = i * ROOM + len(out), r.random()
            if kind < .35:
                call = r.choice(self.calls)
                if call != 'windows' and not later: continue
                if call == 'direct':
                    out += self.go(0xe8, r.choice(later), here)
                    continue
                target = 0x70000000 if call == 'windows' else START + ROOM * r.choice(later)
                self.pointed.add(target)
                out += b'\xb8' + struct.pack('<I', target) + b'\xff\xd0'
            elif kind < .45:
                body = b''.join(self.step() for _ in range(r.randrange(1, 4)))
                out += bytes([0x70 | r.choice(self.conditions), len(body)]) + body
            else: out += self.step()
        here, end = i * ROOM + len(out), r.choice(self.ends)
        if later and end != 'return':
            target = r.choice(later)
            if end == 'jump': return out + self.go(0xe9, target, here)
            self.pointed.add(START + ROOM * target)
            address = struct.pack('<I', START + ROOM * target)
            return out + (b'\xb8' + address + b'\xff\xe0' if end == 'pointer' else b'\x68' + address + b'\xc3')  # jmp eax; push and ret
        return out + b'\xc3'


HARNESS = r'''
#include "guest.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
typedef void Run(Cpu *c);
typedef struct { uint32_t at; Run *all, *some; } Function;
extern const Function functions[PROGRAMS][FUNCTIONS];
static int program, some;
void call_guest(Cpu *c, uint32_t a)
{
    if (a == 0x70000000) { c->eip = M32(c->esp), c->esp += 4, c->eax = 7, c->ecx = 99; return; }
    for (int i = 0; i < FUNCTIONS; ++i) if (functions[program][i].at == a) { (some ? functions[program][i].some : functions[program][i].all)(c); return; }
    printf("program %d: call %x\n", program, a), exit(2);
}
void guest_resume(Cpu *c, uint32_t entry, uint32_t expected, uint32_t slot)
{
    while (c->esp <= entry && (c->eip != expected || c->esp <= slot) && c->eip >= functions[program][0].at && !(c->eip - functions[program][0].at & (ROOM - 1))) {
        c->frame = entry;
        call_guest(c, c->eip);
    }
}
void missing(Cpu *c, uint32_t a) { (void)c; printf("missing %x\n", a); exit(2); }
void unsupported(uint32_t a, const char *what) { printf("unsupported %x %s\n", a, what); exit(2); }
void guest_fault(Cpu *c, uint32_t code) { (void)c; printf("fault %x\n", code); exit(2); }
static uint64_t seed = 88172645463325252u;
static uint32_t any(void) { seed ^= seed << 13, seed ^= seed >> 7, seed ^= seed << 17; return (uint32_t)(seed >> 16) >> (seed & 31); }
enum { DATA = 0x20000, STACK = 0x30000 };
int main(void)
{
    if (mmap(GUEST_MEMORY + 0x10000, 0x30000, PROT_READ | PROT_WRITE, MAP_FIXED | MAP_PRIVATE | MAP_ANON, -1, 0) == MAP_FAILED) return puts("no memory"), 2;
    int wrong = 0;
    for (program = 0; program < PROGRAMS; ++program) for (int round = 0; round < 400; ++round) {
        Cpu start = {0}, end[2];
        uint8_t data[2][64];
        start.eax = any(), start.ecx = any(), start.edx = any(), start.esi = any(), start.edi = any();
        start.cf = any() & 1, start.zf = any() & 1, start.sf = any() & 1, start.of = any() & 1, start.pr = any() & 255;
        start.ebx = DATA, start.ebp = start.esp = STACK;
        for (some = 0; some < 2; ++some) {
            memset(&M8(DATA), 0, 64), M32(STACK) = 0x1234;
            end[some] = start;
            call_guest(&end[some], functions[program][round % FUNCTIONS].at);
            if (end[some].eip != 0x1234) guest_resume(&end[some], STACK, 0x1234, STACK);
            memcpy(data[some], &M8(DATA), 64);
        }
        if (memcmp(end, end + 1, 8 * 4) || end[0].eip != 0x1234 || end[1].eip != 0x1234 || memcmp(data[0], data[1], 64)) {
            if (wrong++ < 5) printf("program %d round %d: differs\n", program, round);
        }
    }
    printf("%d differ\n", wrong);
    return wrong != 0;
}
'''


class Kept(unittest.TestCase):
    def test_knows_every_macro_that_touches_a_flag(self):
        with open(os.path.join(ROOT, 'convert', 'runtime', 'guest.h')) as f:
            macros = dict(re.findall(r'^#define (\w+)(?:\([^)]*\))? (.*)$', f.read().replace('\\\n', ' '), re.M))
        ours = {'LOAD_BACK', 'LOAD', 'SAVE_FOR', 'SAVE', 'ENTRY', 'RETURN', 'CALLED', 'JUMP', 'GO', 'SET_STACK', 'FAULT'}  # calls themselves
        touching = set(flags.NAMES)
        while more := {n for n, body in macros.items() if n not in touching | ours and touching & set(re.findall(r'\w+', body))}:
            touching |= more
        self.assertEqual(touching - set(flags.NAMES), set(flags.MACROS))

    def test_effects(self):
        C, Z, S, O, P = 1, 2, 4, 8, 16
        for text, expected in {
            '{ uint32_t r=ADD(32,eax,1u); eax=r; }': (0, 31), '{ uint32_t r=ADC(32,eax,1u); eax=r; }': (C, 31),
            '{ uint32_t keep=cf; uint32_t r=ADD(32,eax,1u); cf=keep; eax=r; }': (0, 30), 'cf=!cf;': (C, C), '(zf|(sf!=of))': (Z | S | O, 0),
            '{ uint32_t r=SHL(32,eax,0x3u); eax=r; }': (0, 31), '{ uint32_t r=SHL(32,eax,ecx); eax=r; }': (0, 0),
            '{ uint32_t r=SHL(32,eax,0x20u); eax=r; }': (0, 0), 'SUB(32,eax,v); if(zf) { ecx=1; } else { eax=v; }': (0, 31),
            'while(ecx) { SUB(8,1,2); if(!zf) break; }': (Z, 0), 'PUSH(FLAGS);': (31, 0), 'if(x) cf=1;': (0, 0), 'c->fsw&=~0x400u;': (0, 0),
        }.items():
            self.assertEqual(flags.effect(text), expected, text)

    def test_same_results(self):
        with tempfile.TemporaryDirectory() as folder:
            exe = os.path.join(folder, 'small.exe')
            with open(exe, 'wb') as f:
                f.write(minimal_pe())
            out, table, fewer = ['#include "guest.h"'], [], 0
            for n in range(PROGRAMS):
                program, writer = convert.Program(exe), Writer(n)
                program.image = bytearray(0x1000) + writer.code + bytes(0x8000)  # the small file's other sections, empty
                program.code = [(START, START + ROOM * FUNCTIONS)]
                at = [START + ROOM * i for i in range(FUNCTIONS)]
                program.find(at)
                program.pointed = writer.pointed  # not all of them, as find thinks now
                found, problems = flags.Flags([program]), []
                fewer += sum(found.returned(f) != 31 for f in at) + sum(found.at_start[f] != 31 for f in at)
                for name, known in (('all', flags.Everything()), ('some', found)):
                    text = '\n'.join('\n'.join(convert.write_function(program, f, problems, known)) for f in at)
                    out += [f'static void {name}{n}_{f:08x}(Cpu *c);' for f in at] + [re.sub(r'\bsub_', f'{name}{n}_', text).replace('\nvoid ', '\nstatic void ')]
                self.assertEqual(problems, [])
                table.append('{' + ','.join(f'{{0x{f:x},all{n}_{f:08x},some{n}_{f:08x}}}' for f in at) + '}')
            self.assertGreater(fewer, PROGRAMS * FUNCTIONS)  # or this tests nothing
            out.append('typedef struct { uint32_t at; void (*all)(Cpu *), (*some)(Cpu *); } Function;')
            out.append(f'const Function functions[{PROGRAMS}][{FUNCTIONS}]={{{",".join(table)}}};')
            for name, text in (('main', HARNESS), ('code', '\n'.join(out))):
                with open(os.path.join(folder, name + '.c'), 'w') as f:
                    f.write(text)
            program_path = os.path.join(folder, 'flags')
            subprocess.run([shutil.which('clang') or shutil.which('cc'), '-O1', '-w', f'-DPROGRAMS={PROGRAMS}', f'-DFUNCTIONS={FUNCTIONS}', f'-DROOM={ROOM}', '-I',
                            os.path.join(ROOT, 'convert', 'runtime'), *(os.path.join(folder, n + '.c') for n in ('main', 'code')), '-o', program_path], check=True)
            result = subprocess.run([program_path], capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == '__main__':
    unittest.main()
