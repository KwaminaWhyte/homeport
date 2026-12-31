"""The Windows calls that the bridge for 32-bit programs has, read from the lists in its sources."""
import functools, glob, os, re

CONVERT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def spawn_names(text):
    """The calls of the C library that start a program: SPAWN("vp", ...) in a list stands for four of them."""
    return {f'_{letters}{call}{form}' for form in re.findall(r'\bSPAWN(?:64)?\("(\w+)"', text) for letters in ('', 'w') for call in ('spawn', 'exec')}


def names_in(text):
    """The names in one source file, however its lists write them."""
    text = re.sub(r'^#define (?:.*\\\n)*.*$', lambda m: '' if m[0].startswith('#define CRT') else m[0], text, flags=re.M)
    names = set(re.findall(r'\b(?:CALL|OWN|BUFFERS|ABSENT|MATH)\((\w+)[,)]', text))
    names.update(re.findall(r'\{"([^\":]+)",(?!\s*nullptr)', text))
    names.update(re.findall(r'^MISSING64\((\w+),', text, re.M))
    names |= spawn_names(text)
    for version in re.findall(r'\bNUMBERED\("(\w+)"\)', text):     # the same calls by number, for each version of the library
        names.update(f'XINPUT1_{version}{number}' for number in re.findall(r'\{"XINPUT1_" version "(#\d+)"', text))
    # The C library: CRT(name), CRT_AS("name", function), and those with a second name for wide text.
    for how, *found in re.findall(r'\bCRT(\w*)\((?:"([^"]+)"(?:, "([^"]+)")?|(\w+)[,)])', text):
        plain = found[2]
        if how.startswith('_SSE'): names.update((f'__libm_sse2_{plain}', f'__libm_sse2_{plain}f', f'_libm_sse2_{plain}_precise'))
        elif how == '_CLASS': # of the library, in the namespace std
            names.update(form.format(found[0]) for form in ('??0{}@std@@QAE@ABV01@@Z', '??4{}@std@@QAEAAV01@ABV01@@Z', '??1{}@std@@UAE@XZ', '??_E{}@std@@UAEPAXI@Z', '??_G{}@std@@UAEPAXI@Z', '??0{}@std@@QAE@PBD@Z'))
        elif how.endswith('_FLOAT'): names.add(f'{plain}f')
        else: names.update(found, (f'{name}_s' for name in found[:2] if name) if how == '_DIGITS' else (), (f'{plain}f',) if how.endswith('_SIZES') else ())
    if variables := re.search(r'^static uint32_t place_of\(.*?^\}', text, re.M | re.S):
        names.update(re.findall(r'\bname == "([^"]+)"', variables[0]))
    return names - {''}


def opengl_names():
    """The functions of OpenGL and GLU that both bridges make from lists."""
    names = []
    for path, pattern in ('../kit/src/opengl/gl_names.inc', r'\bGL\((\w+), \d'), ('shared/glu_calls.inc', r'^GLU\((\w+),'):
        with open(os.path.join(CONVERT, path), encoding='utf-8') as f:
            names += re.findall(pattern, f.read(), re.M)
    return names


def shared_names():
    """The calls that both bridges take from the lists in the headers of shared/: #define THESE_CALLS(X) X(Name) X("Name", function)."""
    names = set()
    for path in glob.glob(f'{CONVERT}/shared/*.h'):
        with open(path, encoding='utf-8') as f:
            lists = ' '.join(re.findall(r'^#define \w+_CALLS\w*\(X\) (?:.*\\\n)*.*$', f.read(), re.M))
        names.update(re.findall(r'\bX\("?(\w+)"?[,)]', lists))
        for name in re.findall(r'\b\w+_TWICE\(X, "(\w+)"', lists): names.update((name, f'K32{name}'))
    return names


def with_same(names, wide=False):
    """And the names in crt_same.inc that do what one of these does."""
    with open(os.path.join(CONVERT, 'shared/crt_same.inc'), encoding='utf-8') as f:
        same = {name: other for only_64, name, other in re.findall(r'\bSAME_NAME(64)?\("(\w+)", "(\w+)"\)', f.read()) if wide or not only_64}

    def last(name): return last(same[name]) if name not in names and name in same else name
    return names | {name for name in same if last(name) in names}


@functools.cache
def bridge_calls():
    names = {*opengl_names(), *shared_names()}
    for path in [f'{CONVERT}/shared/bridge64_d3dx_missing.inc', *(p for folder in ('runtime', 'bridge', 'shaders', 'shared') for p in glob.glob(f'{CONVERT}/{folder}/*.cpp'))]:
        with open(path, encoding='utf-8') as f:
            names |= names_in(f.read())
    return with_same(names)


def not_there(imports, names):
    """What a program with these imports, (slot, library, name), is told when it is converted, and the lines for its .log. Such a call
    has a place in the program all the same, which stops it by name when it is made: many are never made."""
    lacking = sorted({f'{library}{name}' if name[0] == '#' else name for _, library, name in imports} - names)
    if not lacking: return '', []
    return f'; {len(lacking)} calls the bridge lacks: ' + ', '.join(lacking[:12]) + ' ...' * (len(lacking) > 12), [f'not in the bridge: {name}\n' for name in lacking]
