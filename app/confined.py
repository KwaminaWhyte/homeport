"""Runs a free tool on a package that nobody has looked into: with no way to the network, to other programs, or to the
person's files, and with an end to its time and its memory. macOS's own sandbox-exec sees to it.

    Tool(program)                                    what the program needs to start
    command(tool, options, read, out, temporary)     the whole command
    works()                                          whether this Mac can do it. Without it no tool may run
    memory(pid)                                      bytes that a program holds now

Everything is forbidden that is not named here. A tool may read the package and what lies directly beside it (further
volumes and cabinets), itself with its libraries, and what every program of macOS reads. It may write into its own new
folder and the temporary one. It may start nothing."""
import ctypes, functools, os, re, subprocess

SANDBOX = '/usr/bin/sandbox-exec'
RULES = '''(version 1)
(deny default)
(import "system.sb")
(deny mach-lookup (xpc-service-name-prefix ""))
(deny network*)
(deny appleevent-send)
(allow file-read-metadata (path-ancestors (param "BESIDE")) (path-ancestors (param "OUT")) (path-ancestors (param "TEMPORARY")) (path-ancestors (param "PROGRAM")))
(allow file-read* (literal (param "BESIDE")) (require-all (vnode-type REGULAR-FILE) (regex (string-append "^" (regex-quote (param "BESIDE")) "/[^/]+$"))))
(allow file-read* file-write* (subpath (param "OUT")) (subpath (param "TEMPORARY")))
(allow file-write* (literal "/dev/null"))
(allow process-exec* file-read* file-map-executable (literal (param "PROGRAM")))
'''
BREWED = re.compile(r'(/opt/homebrew|/usr/local|/opt/local)/')
WRAPPER = re.compile(r'#!/bin/(?:ba)?sh\s+exec "(/[^"$`]+)" "\$@"\s*')     # what Homebrew puts before some programs


def links(path):
    """Every link that is followed on the way to a file, wherever in its path it is."""
    found, at, rest = [], '/', [p for p in path.split('/') if p]
    while rest and len(found) < 50:
        step = rest.pop(0)
        at = os.path.normpath(os.path.join(at, step))
        if os.path.islink(at):
            found.append(at)
            to = os.readlink(at)
            rest = [p for p in to.split('/') if p] + rest
            at = '/' if to.startswith('/') else os.path.dirname(at)
    return found


def first_line(path):
    with open(path, 'rb') as f:
        line = f.readline(1000)
    return line.decode('utf-8', 'replace').strip() if line.startswith(b'#!') else ''


class Tool:
    """`start`: the command without its options, `reads`: folders it lies in, `starts`: folders whose programs it consists of."""

    def __init__(self, program):
        program = os.path.realpath(program)
        self.reads, self.starts = [], []
        words = first_line(program)[2:].split()
        if words and os.path.basename(words[0]) in ('sh', 'bash'):
            program, words = self._behind(program)
        self.start = [program]
        here = os.path.dirname(program)
        if words:       # a script: its interpreter is the program that runs, and it brings a tree of its own
            python, tree = os.path.realpath(words[0]), os.path.dirname(os.path.dirname(os.path.realpath(words[0])))
            if not os.path.isabs(words[0]) or not re.match(r'python[\d.]*$', os.path.basename(python)) or tree in ('/', '/usr', os.path.expanduser('~')):
                raise ValueError(f'{program} is a script that Homeport does not start')
            self.start = [words[0], *words[1:], program]
            self.starts.append(tree)
            self.reads += [os.path.dirname(words[0])]
            for root in (os.path.dirname(here), os.path.dirname(os.path.dirname(words[0]))):   # an environment of Python's own
                if os.path.isfile(os.path.join(root, 'pyvenv.cfg')):
                    self.reads.append(root)
        if here not in ('/', os.path.expanduser('~')):
            self.reads.append(here)
        for path in (program, *self.starts):
            if brewed := BREWED.match(path):
                self.reads += [os.path.join(brewed[1], folder) for folder in ('Cellar', 'opt', 'lib')]
        self.reads = list(dict.fromkeys(self.reads))

    def _behind(self, program):
        """The program that a wrapper of one line starts, or Homeport's own sfextract, without the shell."""
        with open(program, encoding='utf-8', errors='replace') as f:
            text = f.read(5000)
        if one := WRAPPER.fullmatch(text):
            target = os.path.realpath(one[1])
            if os.path.isfile(target) and not first_line(target):
                return target, []
        parts = os.path.dirname(os.path.dirname(program))
        python, script = os.path.join(parts, 'python/bin/python3'), os.path.join(parts, 'packages/sfextract_alone.py')
        if os.path.basename(program) == 'sfextract' and os.path.isfile(python) and os.path.isfile(script):
            return script, [python, '-I', '-B']
        raise ValueError(f'{program} is a script that Homeport does not start')


def command(tool, options, read, out, temporary):
    """`read`: the package, `out`: the folder it may write into, or None."""
    lines, given = [RULES], {'BESIDE': os.path.dirname(os.path.realpath(read)), 'OUT': os.path.realpath(out or temporary), 'TEMPORARY': os.path.realpath(temporary),
                             'PROGRAM': os.path.realpath(tool.start[0])}

    def allow(what, how, path):
        name = f'TOOL{len(given)}'
        given[name] = path
        lines.append(f'(allow {what} ({how} (param "{name}")))\n(allow file-read-metadata (path-ancestors (param "{name}")))\n')
    for i, folder in enumerate(tool.reads + tool.starts):
        what = 'process-exec* file-read* file-map-executable' if i >= len(tool.reads) else 'file-read* file-map-executable'
        allow(what, 'subpath', os.path.realpath(folder))
    for path in dict.fromkeys(link for path in (tool.start[0], *tool.reads) for link in links(path)):
        allow('file-read*', 'literal', path)
    return [SANDBOX, *(word for name, value in given.items() for word in ('-D', f'{name}={value}')), '-p', ''.join(lines), *tool.start, *options]


@functools.cache
def works():
    """It cannot be used from inside another sandbox, and a later macOS may lack it or read the rules in another way: so
    one thing that is allowed is tried, and one that is not."""
    def tried(program, *options):
        class Plain: start, reads, starts = [program], [], []
        try:
            return subprocess.run(command(Plain, options, '/usr/share/dict/words', None, '/usr/share'), stdin=subprocess.DEVNULL, capture_output=True, timeout=20).returncode
        except (OSError, subprocess.TimeoutExpired):
            return -1
    return tried('/usr/bin/true') == 0 and tried('/bin/cat', '/usr/bin/true') not in (0, 71, -1)


def memory(pid):
    """What the system counts for the program, with what it has pressed together or put on the disk. 0 when it is gone."""
    room = (ctypes.c_uint64 * 40)()     # struct rusage_info_v0: 16 bytes of name, then numbers of 8 bytes; the eighth is ri_phys_footprint
    try:
        return room[9] if ctypes.CDLL('/usr/lib/libproc.dylib').proc_pid_rusage(pid, 0, ctypes.byref(room)) == 0 else 0
    except (OSError, AttributeError):
        return 0
