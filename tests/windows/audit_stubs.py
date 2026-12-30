#!/usr/bin/env python3
"""Lightweight audit of the converter's Win32 bridge tables (P0-6).

1. No Windows call name may appear twice across the bridge tables: the first table wins, so a
   duplicate silently shadows the other handler.
2. An owned bridge handler that is a one-line success stub (finish(c, 1, ...) or S_OK) must carry
   a comment explaining why it is allowed to succeed.
3. Inline `nothing<...>` entries in the owned table files must carry a comment too.

Run: python3 -B tests/windows/audit_stubs.py [repo-root]
"""
import re
import sys
from pathlib import Path

ROOT = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).resolve().parents[2]
OWNED = [
    "convert/bridge/bridge_extra.cpp",
    "convert/bridge/bridge_kernel.cpp",
    "convert/bridge/bridge_user.cpp",
    "convert/bridge/bridge_shell.cpp",
    "convert/bridge/bridge_calls.cpp",
]


def table_names(path: Path):
    text = path.read_text()
    names = []
    for block in re.finditer(r"BRIDGE_TABLE\(\w+\)\s*\{(.*?)\n\};", text, re.S):
        body = block.group(1)
        for match in re.finditer(
            r'\{\s*"([^"]+)"\s*,|OWN\(\s*(\w+)\s*\)|(?:CALL|ABSENT)\(\s*(\w+)\s*[,)]|BUFFERS\(\s*(\w+)\s*,|'
            r'OWN_METHOD\(\s*(\w+)\s*,\s*(\w+)\s*\)|METHOD\(\s*(\w+)\s*,\s*(\w+)\s*\)',
            body,
        ):
            groups = match.groups()
            if groups[0] is not None:
                names.append(groups[0])
            elif groups[1]:
                names.append(groups[1])
            elif groups[2]:
                names.append(groups[2])
            elif groups[3]:
                names.append(groups[3])
            elif groups[4]:
                names.append(f"{groups[4]}::{groups[5]}")
            elif groups[6]:
                names.append(f"{groups[6]}::{groups[7]}")
    return names


def main():
    problems = []
    seen = {}
    for path in sorted((ROOT / "convert/bridge").glob("bridge_*.cpp")):
        for name in table_names(path):
            # Interface methods are qualified with their interface, so identical names are duplicates.
            if name in seen and not name.startswith(("COMCTL32#")):
                problems.append(f"duplicate bridge entry {name!r}: {seen[name]} and {path.name}")
            seen.setdefault(name, path.name)

    success = re.compile(
        r"^\s*(?:static\s+)?void\s+bridge_\w+\(Cpu \*c\)\s*\{\s*"
        r"finish\(c,\s*(?:1|static_cast<uint32_t>\(S_OK\)),"
    )
    nothing = re.compile(r"\bnothing<\d+(?:\s*,\s*\d+)?>")
    for relative in OWNED:
        path = ROOT / relative
        if not path.exists():
            continue
        for number, line in enumerate(path.read_text().splitlines(), 1):
            if success.match(line) and "/*" not in line and "//" not in line and "log_unimplemented" not in line:
                problems.append(f"{relative}:{number}: success stub without a comment: {line.strip()}")
            if nothing.search(line) and "/*" not in line and "//" not in line:
                if "{" in line and "\"" in line:
                    problems.append(f"{relative}:{number}: nothing<> entry without a comment: {line.strip()}")
    if problems:
        print("\n".join(problems))
        return 1
    print(f"stub audit passed ({len(seen)} bridged names)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
