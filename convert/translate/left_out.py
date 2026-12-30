"""Which of a game's DLLs its converted program does without.

On Windows a DLL that cannot load stops nobody but the one who loads it. So a DLL that cannot be converted, or that would not load on
Windows either, is left out with a line that says why: LoadLibrary fails for it, and the game goes on. Only when the program itself, or
a DLL that it cannot start without, imports it, there is no program."""
import hashlib, os, struct, sys
import pefile
from packed import entropy

NOT_FOUND, NO_SUCH_EXPORT = 126, 127    # what GetLastError says after LoadLibrary: ERROR_MOD_NOT_FOUND, ERROR_PROC_NOT_FOUND


def file_table(modules):
    """guest_files in program.c, from [(a DLL's number, its file)]: the program may load it under another name."""
    rows = ''
    for number, path in modules:
        with open(path, 'rb') as f:
            rows += '    {%du, "%s"},\n' % (number, hashlib.sha256(f.read()).hexdigest())
    return f'#include "guest_files.h"\nconst GuestFile guest_files[] = {{\n{rows}    {{0, 0}}}};\n'


def hides_code(pe):
    """Whether some part that may run is no code yet, though the DLL does not begin in it: a protection's own, as in PunkBuster."""
    return any(s.Characteristics & 0x20000000 and s.SizeOfRawData >= 0x4000 and entropy(s.get_data()[:1 << 20]) > 7.2 for s in pe.sections)


class LeftOut(dict):
    """{the DLL's name as import lists have it: (its file, why, the error of LoadLibrary)}"""

    def add(self, path, why, error=NOT_FOUND):
        name = os.path.basename(path)
        self[os.path.splitext(name)[0].upper()] = name, str(why).removeprefix(f'{path}: '), error

    def read(self, path, read_program, imported=True):
        """A DLL to convert, or None when that cannot be. One that nobody imports is left out sooner: most games can do without it, and
        none goes on when it stops in there."""
        try:
            module = read_program(path)
        except SystemExit as why:
            return self.add(path, why)
        except (pefile.PEFormatError, struct.error, OSError) as why:
            return self.add(path, f'it cannot be read ({why})')
        if not module.module:
            return self.add(path, 'not a DLL')
        if not imported and hides_code(module.pe):
            return self.add(path, 'part of its code is packed or encrypted, as a protection has it')
        return module

    def settle(self, modules, find_export, program=None):
        """The modules whose imports all lead somewhere, which may be the program itself. find_export(module, name, modules by name, path of who asks) exits when there is
        no such export. A DLL that is left out takes those along that import from it."""
        while True:
            by_library, before = {m.library: m for m in ([program] if program else []) + modules}, len(self)
            for m in modules:
                for library, name in m.needed():
                    if library in self:
                        name, why, error = self[library]
                        self.add(m.path, f'needs {name}: {why}', error)
                        break
                    if library in by_library:
                        try:
                            find_export(by_library[library], name, by_library, m.path)
                        except SystemExit as why:
                            self.add(m.path, why, NO_SUCH_EXPORT)
                            break
            if len(self) == before:
                return modules
            modules = [m for m in modules if m.library not in self]

    def find_code(self, module, extra):
        """Its functions. A DLL that the converter cannot make sense of is left out too."""
        try:
            module.find(extra)
        except SystemExit as why:
            self.add(module.path, why)
        except Exception as why:
            self.add(module.path, f'the converter cannot read its code ({type(why).__name__}: {why})')

    def needed_by(self, program):
        """The first one that the program does not start without, or None."""
        return next((self[library] for library, _ in program.needed() if library in self), None)

    def check(self, program):
        if found := self.needed_by(program):
            sys.exit(f'{program.path}: needs {found[0]}: {found[1]}')

    def table(self):
        """guest_left_out in program.c."""
        rows = ''.join('    {"%s", %du},\n' % (name.replace('\\', '\\\\').replace('"', '\\"'), error) for name, (_, _, error) in sorted(self.items()))
        return f'const GuestLeftOut guest_left_out[] = {{\n{rows}    {{0, 0}}}};\n'

    def report(self):
        return ''.join(f'\nleft out: {name}: {why}' for name, why, _ in self.values())
