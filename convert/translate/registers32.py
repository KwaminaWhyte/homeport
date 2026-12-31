"""Which registers a 32-bit function keeps in locals of its own. One that it never names stays in the Cpu, where the functions around it
find it, and one that it only reads need not be stored again. guest.h's macros hold for all of them: each function gets its own."""
import re

R32 = 'eax ecx edx ebx esp ebp esi edi df'.split()
WORD = re.compile(r'\b(?:' + '|'.join(R32) + r')\b')
CHANGED = re.compile(r'(?:--|\+\+|\b(?:POP|SET16)\()(\w+)|\b(\w+)(?:[-+*|&^]|<<|>>)?=(?!=)')
# These macros of guest.h, and of the C that is made around them, do not name the registers that they read or change.
HIDDEN = {'eax edx': re.compile(r'\bI?(?:MUL|DIV)\d+\(|\bRDTSC\('), 'eax ebx ecx edx': re.compile(r'\bCPUID\(')}
BY_ADDRESS = re.compile(r'&(' + '|'.join(R32) + r')\b|\b[A-Z]\w*_\w+\(([^;]*)\);')  # may be changed by what is called


def registers(text):
    """The names that a function's C uses, and those of them that it may change."""
    used, changed = {'esp', *WORD.findall(text)}, {'esp'}
    for names in CHANGED.findall(text): changed.update(names)
    for one, given in BY_ADDRESS.findall(text): changed.update([one] if one else WORD.findall(given))
    for names, macro in HIDDEN.items():
        if macro.search(text):
            used.update(names.split())
            changed.update(names.split())
    if 'FLAGS' in text: used.add('df')
    return [n for n in R32 if n in used], [n for n in R32 if n in used & changed]


def register_lines(lines):
    """What to write before a function: how it declares, loads and stores its registers."""
    used, changed = registers('\n'.join(lines))
    return ['#undef LOAD', '#undef LOAD_REGISTERS', '#undef SAVE_REGISTERS',
            f'#define LOAD(read) uint32_t {", ".join(n for n in used if n != "df")}, cf, zf, sf, of, pr, df; LOAD_BACK(read)',
            f'#define LOAD_REGISTERS ({", ".join(f"{n}=c->{n}" for n in used)})',
            f'#define SAVE_REGISTERS ({", ".join(f"c->{n}={n}" for n in changed)})']
