"""The converter as the app carries it, away from the kit's source.

    convert_alone.py game.exe out_folder [--start ...]
    convert_alone.py --survey game.exe
    convert_alone.py --icon game.exe out.ico"""
import json, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, 'convert'), os.path.join(HERE, 'packages')]


def known_calls():
    """The Windows calls that Homeport has, listed by parts.sh from the sources, which are not in here."""
    with open(os.path.join(HERE, 'convert/calls.json')) as f:
        calls = {name: set(names) for name, names in json.load(f).items()}
    import convert, convert64
    convert.bridge_names, convert64.bridge_names = lambda: calls['bridge'], lambda: calls['bridge64']
    return calls


def icon(path, out):
    """The largest, most colourful icon of the program's first icon group, as an .ico file."""
    import pefile
    pe = pefile.PE(path, fast_load=True)
    pe.parse_data_directories([pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_RESOURCE']])

    def entries(kind):
        for kinds in pe.DIRECTORY_ENTRY_RESOURCE.entries:
            if kinds.id == kind:
                for item in kinds.directory.entries:
                    d = item.directory.entries[0].data.struct
                    yield item.id, pe.get_data(d.OffsetToData, d.Size)
    pictures = dict(entries(3))
    group = next(entries(14))[1]
    best = None
    for i in range(struct.unpack_from('<H', group, 4)[0]):
        width, height, colours, _, planes, bits, size, number = struct.unpack_from('<4B2HIH', group, 6 + 14 * i)
        rank = (width or 256, bits or (4 if colours else 8))
        if number in pictures and (best is None or rank > best[0]):
            best = rank, struct.pack('<4B2HII', width, height, colours, 0, planes, bits, len(pictures[number]), 22), pictures[number]
    with open(out, 'wb') as f:
        f.write(struct.pack('<3H', 0, 1, 1) + best[1] + best[2])


if __name__ == '__main__':
    if sys.argv[1] == '--icon':
        icon(*sys.argv[2:4])
    elif sys.argv[1] == '--survey':
        import survey
        calls = known_calls()
        survey.bridge_calls, survey.kit_calls = lambda: calls['bridge'], lambda: calls['kit']
        sys.argv = ['survey.py', '--json', sys.argv[2]]
        survey.main()
    else:
        import convert
        known_calls()
        convert.main()
