"""Keeps the x87 stack in C variables for as long as the program runs straight on.

The processor's eight numbers live in the Cpu, in a ring that turns with every push and pop. Written that way in C, each
number goes through memory at each step. Between two places where control can come or go, the converter knows how far the
ring has turned, so there it gives each number a variable, x0 to x7, and writes back what is left at the end. The
arithmetic is the same, operation for operation."""
import re

DECLARATIONS = '    double x0,x1,x2,x3,x4,x5,x6,x7; uint32_t xt,xp;'
TOUCHES = re.compile(r'\bST\(|\bFPUSH\(|\bFDROP\(|\bFSW\b|\bc->(?:top|st|fcw)\b|\bFXAM\(|\bFPREM1?\(|\bfpu_(?:(?:load|store)_env|save|restore)\(|\bFPU_PREC\(')
WHOLE = re.compile(r'\bFXAM\(|\bFPREM1?\(|\bfpu_(?:(?:load|store)_env|save|restore)\(|\bc->(?:top|st)\b|\bc->fcw=')  # these need the ring itself
LEAVES = re.compile(r'\bI?DIV\d+\(|\bFAULT\(|\bSAVE\b|\bSET_STACK\(')  # these can hand the Cpu to an exception handler
TOKEN = re.compile(r'\bST\((\d)\)|\bFPUSH\(|\bFDROP\(\);?|\bFSW\b')


def closing(text, at):
    depth = 1
    while depth:
        depth += {'(': 1, ')': -1}.get(text[at], 0)
        at += 1
    return at


class Cache:
    def __init__(self):
        self.used = False
        self.clear()

    def clear(self):
        self.open, self.turn, self.known, self.changed = False, 0, set(), set()

    def flush(self):
        """C that puts everything back in the Cpu, for where control leaves or arrives."""
        if not self.open:
            return ''
        out = ' '.join(f'c->st[(xt+{s})&7]=x{s};' for s in sorted(self.changed))
        if self.turn:
            out += f' c->top=(xt+{self.turn})&7;'
        self.clear()
        return out.strip()

    def rewrite(self, text):
        """The C for one instruction, with variables in place of the ring."""
        if LEAVES.search(text):
            return f'{self.flush()} {text}'.strip()
        if not TOUCHES.search(text):
            return text
        if WHOLE.search(text):
            return f'{self.flush()} {text}'.strip()
        self.used = True
        start = ''
        if not self.open:
            self.open, start = True, 'xt=c->top; xp=!(c->fcw&0x300u); '
        loads = []
        body = self.walk(text, loads, text.startswith('if('))
        return start + ''.join(loads) + body.replace('FPU_PREC(', 'XPREC(')

    def load(self, slot, loads):
        if slot not in self.known:
            loads.append(f'x{slot}=c->st[(xt+{slot})&7]; ')
            self.known.add(slot)

    def walk(self, text, loads, maybe):
        out, at = [], 0
        written = []  # what an assignment sets counts only after its right side was read
        while found := TOKEN.search(text, at):
            between = text[at:found.start()]
            out.append(between)
            if ';' in between:
                self.settle(written)
            at = found.end()
            word = found.group()
            if word.startswith('ST('):
                slot = (self.turn + int(found.group(1))) & 7
                sets = re.match(r'=(?!=)', text[at:])
                if not sets or maybe:
                    self.load(slot, loads)
                if sets:
                    written.append(slot)
                out.append(f'x{slot}')
            elif word.startswith('FDROP'):
                self.settle(written)
                self.known.discard(self.turn)
                self.changed.discard(self.turn)
                self.turn = (self.turn + 1) & 7
            elif word == 'FSW':
                out.append(f'((c->fsw&0xc7ffu)|((xt+{self.turn})&7)<<11)')
            else:
                end = closing(text, at)
                value = self.walk(text[at:end - 1], loads, maybe)
                self.turn = (self.turn - 1) & 7
                self.known.add(self.turn)
                self.changed.add(self.turn)
                out.append(f'x{self.turn}=({value})')
                at = end
        out.append(text[at:])
        self.settle(written)
        return ''.join(out)

    def settle(self, written):
        for slot in written:
            self.known.add(slot)
            self.changed.add(slot)
        written.clear()
