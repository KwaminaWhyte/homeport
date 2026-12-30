"""The DLLs that a program loads while it runs, by the texts in it: it names them whole, or it puts their names together."""
import re

WHOLE = re.compile(rb'(?<![\w\-+.$@~%])[\w\-+.$@~]+\.dll(?![\w\-+$@~])', re.I)
WIDE = re.compile(rb'(?<![\w\-+.$@~%]\0)(?:[\w\-+.$@~]\0)+\.\0d\0l\0l\0(?![\w\-+$@~]\0)', re.I)
TEXT = re.compile(rb'(?<=\0)[\x20-\x7e]{1,99}\.dll(?=\0)', re.I)
WIDE_TEXT = re.compile(rb'(?<=\0\0)(?:[\x20-\x7e]\0){1,99}\.\0d\0l\0l\0(?=\0\0)', re.I)
HOLE = re.compile(r'%[-+ #0-9.]*(?:hs|ls|ws|[sSdiuxXc])')
SURE = 4                        # letters that a pattern or an end has to have besides .dll: fewer fit by chance


def of_both(narrow, wide, data):
    return {m.group().decode('latin-1').lower() for m in narrow.finditer(data)} | {m.group().decode('utf-16le').lower() for m in wide.finditer(data)}


def whole_names(data):
    """In small letters, as everything here."""
    return of_both(WHOLE, WIDE, data)


def endings(data):
    """Patterns for names that are put together: from "%s_mp_x86.dll", or from "_mp_x86.dll" that goes behind something."""
    found = []
    for text in of_both(TEXT, WIDE_TEXT, data):
        text = re.split(r'[\\/]', text)[-1]
        parts = HOLE.split(text)
        if len(parts) == 1 and text[0].isalnum() or sum(map(len, parts)) < SURE + len('.dll'):
            continue
        holes = [r'\d+' if hole[-1] in 'diu' else '[0-9a-f]+' if hole[-1] in 'xX' else '.' if hole[-1] == 'c' else '.+' for hole in HOLE.findall(text)]
        found.append(re.compile(('.+' if len(parts) == 1 else '') + ''.join(re.escape(part) + hole for part, hole in zip(parts, [*holes, '']))))
    return found


def named_among(data, names):
    """Those of the names of the DLLs that are there, in small letters, which the program names."""
    whole, ends = whole_names(data), endings(data)
    return [name for name in sorted(names) if name in whole or any(end.fullmatch(name) for end in ends)]
