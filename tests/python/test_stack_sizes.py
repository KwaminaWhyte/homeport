#!/usr/bin/env python3
"""A 32-bit Windows call takes its own arguments off the stack. The bridge works that out from the kit's declaration, except for the
calls that are written by hand, which say a number: finish(c, result, 5). Here each of those numbers is compared with how much the
call has in the import libraries of tests/windows/imports, and in the kit's headers. One that is wrong moves the program's stack."""
import glob, os, re, sys, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WITHOUT = re.compile(r'(?:msvc|ucrt|vcruntime|crt)')  # the C library leaves its arguments to the caller
LARGE = re.compile(r'\b(?:double|LONGLONG|ULONGLONG|DWORDLONG|LARGE_INTEGER|ULARGE_INTEGER|(?:u?)int64_t|UINT64|INT64|DWORD64|DATE|LONG64|ULONG64)\b')
BY_VALUE = re.compile(r'\b(?:POINT|SIZE|RECT|COORD|SMALL_RECT|GUID|VARIANT|FILETIME|POINTL|BLENDFUNCTION|DECIMAL|CY|IID|CLSID)\b(?!\s*[*&])')


def without_comments(text):
    return re.sub(r'//[^\n]*|/\*.*?\*/', '', text, flags=re.S)


def from_libraries():
    """{name: words}, as the test programs link them: the names came with their sizes from Microsoft's documentation."""
    words = {}
    for path in glob.glob(f'{ROOT}/tests/windows/imports/*.def'):
        if WITHOUT.match(os.path.basename(path)): continue
        with open(path) as f:
            words.update((name, int(size) // 4) for name, size in re.findall(r'^\s*(\w+)@(\d+)', f.read(), re.M))
    return words


def from_headers():
    """{name: words}, by the kit's declarations. Those with a structure by value are left out."""
    words = {}
    for path in glob.glob(f'{ROOT}/kit/src/platform/posix/include/**/*.h', recursive=True):
        with open(path, encoding='utf-8', errors='replace') as f: text = without_comments(f.read())
        for name, given in re.findall(r'\b(?:WINAPI|WSAAPI|STDAPICALLTYPE|APIENTRY)\s+(\w+)\(([^(){};]*)\)\s*;', text):
            if '...' in given or BY_VALUE.search(given): continue
            parts = [p for p in given.split(',') if p.strip() not in ('', 'void')]
            words[name] = sum(2 if LARGE.search(p) and '*' not in p else 1 for p in parts)
    return words


def body_after(text, at):
    start = text.index('{', at)
    depth, end = 1, start + 1
    while depth:
        depth += {'{': 1, '}': -1}.get(text[end], 0)
        end += 1
    return text[start:end]


def arguments_of(text, at):
    """The parts between the brackets that open before `at`."""
    depth, start, parts = 1, at, []
    while depth:
        letter = text[at]
        if letter in '([{': depth += 1
        elif letter in ')]}': depth -= 1
        if depth == 1 and letter == ',' or not depth:
            parts.append(text[start:at].strip())
            start = at + 1
        at += 1
    return parts


def by_hand():
    """(file, name, {the numbers its handler says})"""
    for path in sorted(glob.glob(f'{ROOT}/convert/bridge/*.cpp') + [f'{ROOT}/convert/runtime/threads.cpp', f'{ROOT}/convert/runtime/exceptions.cpp']):
        with open(path, encoding='utf-8') as f: text = without_comments(f.read())
        handlers = {}
        for k in re.finditer(r'^(?:template <([^\n]*)> )?(?:static )?void (\w+)\(Cpu \*c\)\s*\{', text, re.M):
            handlers.setdefault(k[2], []).append((re.findall(r'(?:^|,)\s*(?:[\w ]+?[ *]|auto )(\w+)\s*(?:=[^,]*)?(?=,|$)', k[1] or ''), body_after(text, k.end() - 1)))
        for table in re.finditer(r'\bBRIDGE_TABLE\(\w+\)\s*\{', text):
            entries = body_after(text, table.end() - 1)
            found = [(n, f'bridge_{n}', '') for n in re.findall(r'\bOWN\((\w+)\)', entries)]
            found += [(n, f, g or '') for n, f, g in re.findall(r'\{"(?:\w+!)?(\w+)", (\w+)(?:<([^{}"]*)>)?\}', entries)]
            for name, function, given in found:
                if len(handlers.get(function, ())) != 1: continue
                (parameters, body), = handlers[function]
                known = dict(zip(parameters, arguments_of(given + ')', 0) if given else []))
                said = {arguments_of(body, k.end())[-1] for k in re.finditer(r'\bfinish\(c,', body)}
                said = {known.get(n, n) for n in said}
                numbers = {int(n) for n in said if n.isdigit()}
                if numbers: yield os.path.basename(path), name, numbers


class StackSizes(unittest.TestCase):
    def test_each_call_takes_its_arguments_away(self):
        libraries, headers = from_libraries(), from_headers()
        wrong, compared = [], 0
        for file, name, numbers in by_hand():
            twin = name[:-1] + {'A': 'W', 'W': 'A'}.get(name[-1], name[-1])     # for the other kind of text: as many
            right = next((words[n] for n in (name, twin) for words in (libraries, headers) if n in words), None)
            if right is None: continue
            compared += 1
            if numbers != {right}: wrong.append(f'{file}: {name} takes {sorted(numbers)}, and has {right}')
        print(f'{compared} calls written by hand compared', file=sys.stderr)
        self.assertGreater(compared, 400)
        self.assertEqual(wrong, [])

    def test_the_two_sources_agree(self):
        libraries, headers = from_libraries(), from_headers()
        both = libraries.keys() & headers.keys()
        self.assertGreater(len(both), 200)
        self.assertEqual({n: (libraries[n], headers[n]) for n in both if libraries[n] != headers[n]}, {})


if __name__ == '__main__':
    unittest.main()
