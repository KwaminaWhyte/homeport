"""Microsoft's own libraries. Many games bring some of them along, and their terms do not allow to take them apart: the converter leaves
them alone. Those that the kit answers itself (is_bridged_library in convert.py, is_bridged in convert64.py) are no loss; a game that
cannot start without another one cannot be converted yet."""
import os, re

# By the name of the file or the one that it was made under. The name alone does not count: atlantis.dll is a game's.
NAMES = re.compile(r'''(?ix) msvc[prmi]\d\w* | msvcrtd? | vcruntime\d\w* | concrt\d\w* | vcomp\d\w* | vcamp\d\w* | vccorlib\d\w* | ucrtbased? | mfcm?\d\w* | atl\d*
    | d3dcompiler_\w+ | d3dcsx\w* | d3dx\w+ | d3d\d+\w* | d3dim\w* | d3drm | dxgi\w* | dxcompiler | dxil | ddraw\w* | dinput\d* | dsound\w* | dsetup\w* | dpnet\w* | dplay\w* | dpv\w+ | dmusic
    | xinput\w+ | xaudio2\w* | x3daudio\w* | xapofx\w* | xactengine\w* | gameinput\w*
    | dbghelp | dbgcore | dbgeng | symsrv | imagehlp | gdiplus | unicows | riched(it|20|32) | msvbvm\d+ | vb\d\w* | oleaut32 | olepro32 | asycfilt | comcat | stdole\w*
    | comctl32 | comdlg32 | msxml\d\w* | winhttp | wininet | urlmon | quartz | qedit | msdmo | wmvcore | msvfw32 | avifil32 | msacm32 | opengl32 | glu32
    | mscom\w+ | msflxgrd | mshflxgd | mswinsck | msinet | richtx32 | tabctl32 | webview2loader | microsoft\W.*''')
# Those among them that a game brings because Windows has none. A program that asks for one at its start does not start without it.
BROUGHT = re.compile(r'(?i)msvc[prmi]\d\w*|msvcrtd|vcruntime\d\w*|concrt\d\w*|vcomp\d\w*|vcamp\d\w*|vccorlib\d\w*|ucrtbased|mfcm?\d\w*|atl\d*|msvbvm\d+|unicows')
# Add-ons of DirectX that a game brings too. The kit has a part of their calls, so it depends on what the program asks for.
ADDED = re.compile(r'(?i)d3dcompiler_\d+|d3dx(9|10|11)_\d+')
WHY = 'it is Microsoft\'s, whose terms do not allow to convert it, and the kit has none of its own yet'
WORDS = 'CompanyName', 'OriginalFilename'
LARGEST = 256 << 20


def by_name(name):
    """Whether a library of that name, without its .dll, would be one of them."""
    return NAMES.fullmatch(name) is not None


def is_brought(name):
    return BROUGHT.fullmatch(name) is not None


def is_added(name):
    return ADDED.fullmatch(name) is not None


def record(data):
    """What the version record of a program says of its maker and its first name."""
    said = {}
    for word in WORDS:
        key = (word + '\0').encode('utf-16le')
        if (at := data.find(key)) >= 0:
            text = data[at + len(key):at + len(key) + 600].decode('utf-16le', 'replace').lstrip('\0')
            said[word] = text.partition('\0')[0].strip()
    return said


def is_microsofts(path, name='', data=None):
    """By what the file says of itself. `name` is what a game calls it, when the file here has another one."""
    try:
        if data is None:
            if os.path.getsize(path) > LARGEST:
                return False
            with open(path, 'rb') as f:
                data = f.read()
    except OSError:
        return False
    said = record(data)
    names = os.path.basename(name or path), said.get('OriginalFilename', '')
    return said.get('CompanyName', '').lower().startswith('microsoft corp') and any(by_name(os.path.splitext(name)[0]) for name in names)


def in_words(names):
    names = list(names)
    return names[0] if len(names) == 1 else ', '.join(names[:-1]) + ' and ' + names[-1]


def lacking(names):
    """What to tell the player."""
    one = len(names) == 1
    return f'This game needs Microsoft\'s {in_words(names)}. {"Its" if one else "Their"} terms do not allow Homeport to convert {"it" if one else "them"}, ' \
           f'and Homeport has no {"library" if one else "libraries"} of its own for {"it" if one else "them"} yet.'
