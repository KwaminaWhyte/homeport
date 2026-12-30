"""Tells a program whose code is packed or encrypted, which no converter can read ahead of time. UPX is taken off by upx.py."""
import math


def entropy(data):
    """How evenly bytes are spread, from 0 to 8. Machine code stays below 7."""
    counts = [data.count(bytes([b])) for b in range(256)] if data else []
    return -sum(n / len(data) * math.log2(n / len(data)) for n in counts if n)


PACKED = 'its code is packed or encrypted. It unpacks itself while it runs, and Homeport needs the code before that'


def is_packed(pe):
    """Whether what a program begins with is no code yet, by its bytes: what a packer leaves looks like noise. The part it begins
    in tells more than the parts marked as code, because some packers mark none. Or it begins as usual and has hidden code."""
    if hides_code(pe):
        return True
    begin = pe.get_section_by_rva(pe.OPTIONAL_HEADER.AddressOfEntryPoint) if pe.OPTIONAL_HEADER.AddressOfEntryPoint else None
    return bool(begin) and entropy(begin.get_data()[:1 << 20]) > 7.2


def hides_code(pe):
    """Whether a part called resources has none, may run, and looks like noise: code that somebody added to a finished program
    and that shows itself only while it runs. Nobody can say what it does."""
    where = pe.OPTIONAL_HEADER.DATA_DIRECTORY[2].VirtualAddress if len(pe.OPTIONAL_HEADER.DATA_DIRECTORY) > 2 else 0
    for s in pe.sections:
        if s.Name.rstrip(b'\0') == b'.rsrc' and s.Characteristics & 0x20000000 and s.SizeOfRawData >= 0x1000:
            if not s.VirtualAddress <= where < s.VirtualAddress + max(s.Misc_VirtualSize, s.SizeOfRawData) and entropy(s.get_data()[:1 << 20]) > 7.2:
                return True
    return False


def mapped(pe):
    """The program as it lies in memory, zeros to its end. pefile puts it together from the header on: from a bytearray it grows in place,
    from bytes each section leaves another copy of all before it, 200 MB for a program of 20."""
    header, pe.header = pe.header, bytearray(pe.header)
    image = pe.get_memory_mapped_image()
    pe.header = header
    image.extend(bytes(max(0, pe.OPTIONAL_HEADER.SizeOfImage - len(image))))
    return image


def format_tables(pe, base):
    """Where a program's file keeps its exports, imports, relocations and debugging notes. The numbers there count from the start of
    the program, and in a large one they look like addresses of its code. (Learned from BPRecomp.)"""
    listed = enumerate(pe.OPTIONAL_HEADER.DATA_DIRECTORY)
    return [(base + d.VirtualAddress, base + d.VirtualAddress + d.Size) for i, d in listed if i in (0, 1, 5, 6, 12, 13) and d.VirtualAddress and d.Size]
