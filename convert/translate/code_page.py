"""The 8-bit code page that a program expects, by the language it was made for. Windows has it from its own setting; a converted program
says it itself (kit/src/platform/posix/code_page.h), and does not when it is 1252."""
import struct

PLAIN = 1252
BY_LANGUAGE = {  # the lower ten bits of a language number
    0x01: 1256, 0x02: 1251, 0x04: 936, 0x05: 1250, 0x08: 1253, 0x0d: 1255, 0x0e: 1250, 0x11: 932, 0x12: 949, 0x15: 1250, 0x18: 1250, 0x19: 1251, 0x1a: 1250,
    0x1b: 1250, 0x1c: 1250, 0x1e: 874, 0x1f: 1254, 0x20: 1256, 0x22: 1251, 0x23: 1251, 0x24: 1250, 0x25: 1257, 0x26: 1257, 0x27: 1257, 0x29: 1256, 0x2a: 1258,
    0x2c: 1254, 0x2f: 1251, 0x3f: 1251, 0x40: 1251, 0x44: 1251, 0x50: 1251}
BY_PLACE = {0x0404: 950, 0x0c04: 950, 0x1404: 950, 0x0c1a: 1251, 0x1c1a: 1251, 0x082c: 1251}    # Chinese and Serbian are written in two ways
KNOWN = {PLAIN, *BY_LANGUAGE.values(), *BY_PLACE.values()}
RESOURCES, VERSION = 2, 16


def page_for(language):
    return BY_PLACE.get(language) or BY_LANGUAGE.get(language & 0x3ff, PLAIN)


def leaves(entries):
    """(kind, language, its data) of every resource."""
    for kind in entries:
        for name in getattr(getattr(kind, 'directory', None), 'entries', ()):
            for leaf in getattr(getattr(name, 'directory', None), 'entries', ()):
                if hasattr(leaf, 'data'):
                    yield kind.id, leaf.data.lang | leaf.data.sublang << 10, leaf.data.struct


def translations(block):
    """The pairs of language and code page in a version resource."""
    key = 'Translation'.encode('utf-16-le')
    at = block.find(key)
    if at < 6:
        return []
    size, start = struct.unpack_from('<H', block, at - 4)[0], (at + len(key) + 2 + 3) & ~3
    return list(struct.iter_unpack('<HH', block[start:start + size][:min(size, len(block) - start) & ~3])) if start < len(block) else []


def page_of(pe, asked=None):
    """The page, and what it was told by."""
    if asked:
        return asked, 'as the recipe says'
    try:
        pe.parse_data_directories([RESOURCES])
        every = list(leaves(pe.DIRECTORY_ENTRY_RESOURCE.entries))
        said = [pair for kind, _, data in every if kind == VERSION for pair in translations(pe.get_data(data.OffsetToData, data.Size))]
    except Exception:       # damaged, or there are none
        return PLAIN, 'it has no resources to tell'
    named = [(language, page) for language, page in said if language & 0x3ff or page in KNOWN - {PLAIN}]
    if named:
        pages = {page_for(language) if language & 0x3ff else page for language, page in named}
        return pages.pop() if len(pages) == 1 else PLAIN, 'by its version resource: ' + ', '.join(f'language {language:04x}' for language, _ in named)
    languages = {language for _, language, _ in every}
    if len(languages) == 1 and (one := languages.pop()) & 0x3ff:
        return page_for(one), f'all its resources are in language {one:04x}'
    return PLAIN, 'no single language is told'


class CodePage:
    def __init__(self, pe, asked=None):
        self.number, self.why = page_of(pe, asked)

    def code(self):
        """A line for program.c."""
        return f'const unsigned kit_code_page = {self.number};\n' if self.number != PLAIN else ''

    def report(self):
        return f'\ncode page {self.number}: {self.why}'
