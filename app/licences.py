#!/usr/bin/env python3
"""licences.py <parts folder> <build folder> <packages of the build's Python> <uv's Python>: the licence texts of everything in the parts.

It writes <parts folder>/licences and ends with an error, naming each one, when a text is missing or empty, or when the parts
hold a program, a library or a package that no text here is for. Run by parts.sh, last.
Texts that nothing on a build Mac brings along are in app/licences: those of code that is built into another program, such as bzip2 in Python.
"""
import fnmatch
import glob
import os
import re
import subprocess
import sys

BREW = '/opt/homebrew/opt'
OURS = 'app/licences'


class Text:
    """One text: a whole file, the comment in it that holds `word`, or words of our own (`say`)."""

    def __init__(self, title, path=None, word=None, say=None):
        self.title, self.path, self.word, self.say = title, path, word, say

    def read(self):
        """The text, or raises ValueError with what is wrong."""
        if self.say:
            return self.say
        if not self.path or not os.path.isfile(self.path):
            raise ValueError(f'{self.title}: there is no {self.path}')
        with open(self.path, encoding='utf-8', errors='replace') as f:
            text = f.read()
        if self.word:
            text = next((c for c in re.findall(r'/\*.*?\*/', text, re.S) if self.word in c), '')
        if not text.strip():
            raise ValueError(f'{self.title}: {self.path} has no text')
        if not re.search(r'copyright|licen[sc]e|permission|public domain', text, re.I) or '<html' in text.lower():
            raise ValueError(f'{self.title}: {self.path} is not a licence')
        pieces = re.split(r'^==== (.+) ====$', text, flags=re.M)  # some files hold several, with a heading each
        for title, body in zip(pieces[1::2], pieces[2::2]):
            if not body.strip():
                raise ValueError(f'{self.title}: {self.path} has nothing below "{title}"')
        return text.strip('\n')


def gather(papers, parts):
    """`papers`: name of the file, what it is for (patterns below the parts folder), its texts. Returns the files and what is wrong."""
    files, wrong = {}, []
    for name, _, texts in papers:
        said = []
        for text in texts:
            try:
                said.append((text.title, text.read()))
            except ValueError as e:
                wrong.append(str(e))
        files[name] = '\n\n'.join(body if len(texts) == 1 else f'==== {title} ====\n\n{body}' for title, body in said) + '\n'
    known = [pattern for _, patterns, _ in papers for pattern in patterns]
    held = carried(parts)
    wrong += [f'{path} is in the app, and app/licences.py has no text for it' for path in held if not any(fnmatch.fnmatch(path, p) for p in known)]
    wrong += [f'app/licences.py has a text for {p}, which is not in the app' for p in known if not fnmatch.filter(held, p)]
    return files, wrong


def carried(parts):
    """Every Mach-O file, every Windows library, every Python package and every folder of data in the parts."""
    held = [os.path.relpath(p, parts) for p in glob.glob(os.path.join(parts, 'packages/*')) + glob.glob(os.path.join(parts, 'rr95data/*'))]
    for folder, _, names in os.walk(parts):
        for name in names:
            path = os.path.join(folder, name)
            with open(path, 'rb') as f:
                start = f.read(4)
                if (start in (b'\xcf\xfa\xed\xfe', b'\xca\xfe\xba\xbe') or start[:2] == b'MZ') and not os.path.relpath(path, parts).startswith('packages/'):
                    held.append(os.path.relpath(path, parts))
    return sorted(held)


def said(*command):
    return subprocess.run(command, check=True, capture_output=True, text=True).stdout


def formula(name):
    """The version that Homebrew built, and the source and patches with their checksums, as its recipe names them."""
    version = os.path.basename(os.path.realpath(f'{BREW}/{name}'))
    with open(f'{BREW}/{name}/.brew/{name}.rb', encoding='utf-8') as f:
        return version, sources(f.read())


def sources(recipe):
    return re.findall(r'^\s*url "(https://[^"]+)"\n(?:\s*mirror "[^"]+"\n)*\s*sha256 "([0-9a-f]{64})"', recipe, re.M)


def library(name):
    """The folder, address and checksum of one of the libraries that libraries.sh builds."""
    with open('app/libraries.sh', encoding='utf-8') as f:
        script = f.read()
    checksum, address = re.search(rf'^fetch {name}\.tar\.gz ([0-9a-f]{{64}}) \\\n\s*(\S+)', script, re.M).groups()
    return re.search(rf'^library {name} (\S+)', script, re.M)[1], address, checksum


def unpackers():
    """The version of each program and library that unpackers.sh builds, with the address and checksum of its source."""
    with open('app/unpackers.sh', encoding='utf-8') as f:
        found = re.findall(r'^fetch (\w+)\.tar\.\w+ ([0-9a-f]{64}) \\\n\s*(\S+) (\w+)', f.read(), re.M)
    return {name: (re.search(r'(\d+(?:\.\d+)+)(?:-b2-nodocs)?\.tar', address)[1], [(address, checksum)], folder) for name, checksum, address, folder in found}


def gcem(built, fluid):
    """The folder, address and checksum of the mathematics that FluidSynth's own build fetches and compiles in."""
    with open(os.path.join(built, fluid, 'cmake_admin/FindGCEM.cmake'), encoding='utf-8') as f:
        revision, checksum = re.search(r'GCEM_REVISION "(\w+)"\)\s*set\(GCEM_HASH "(\w+)"', f.read()).groups()
    return os.path.join(built, 'fluid/gcem-extracted', f'gcem-{revision}'), f'https://github.com/kthohr/gcem/archive/{revision}.zip', checksum


def innoextract(build):
    """The folder, commit and version of the innoextract that tools.sh builds."""
    with open('app/tools.sh', encoding='utf-8') as f:
        script = f.read()
    commit, version = re.search(r'\binno=([0-9a-f]{40})\b', script)[1], re.search(r'looked after, version ([\d.]+),', script)[1]
    folder = next(iter(sorted(glob.glob(f'{build}/innoextract-{commit[:12]}-*'), key=os.path.getmtime, reverse=True)), f'{build}/innoextract')
    return folder, commit, version  # its own file VERSION says only "dev"

def tool_source(name, build):
    """The folder, commit, checksum and address of a tarball that tools.sh builds: farc or balrogg."""
    with open('app/tools.sh', encoding='utf-8') as f:
        script = f.read()
    commit = re.search(rf'\b{name}=([0-9a-f]{{40}})\b', script)[1]
    checksum = re.search(rf'\b{name}_sha=([0-9a-f]{{64}})\b', script)[1]
    folder = f'{build}/{name}-{commit[:12]}'
    return folder, commit, checksum, f'https://github.com/{"Enn3Developer/farc" if name == "farc" else "iczelia/balrogg"}/archive/{commit}.tar.gz'


def fluidsynth_options():
    with open('app/libraries.sh', encoding='utf-8') as f:
        script = f.read()
    left_out = re.search(r'^for option in (.*?); do$', script, re.S | re.M)[1].replace('\\', ' ').split()
    font = re.search(r'^library fluid .*?(-DDEFAULT_SOUNDFONT=\S+)', script, re.M)[1]
    return f'cmake, {font} and with these left out: ' + ', '.join(left_out)


def go_modules(program):
    """What a Go program was built from: name, version, folder and Go's checksum of each module, its own first. tools.sh builds go-unarc from a
    copy that it changed, and Go does not write down which version that was."""
    cache = said('go', 'env', 'GOMODCACHE').strip()
    with open('app/tools.sh', encoding='utf-8') as f:
        own = 'github.com/n0madic/go-unarc@' + re.search(r'\bunarc=(v\S+)', f.read())[1]
    checksum = re.search(r'"Sum": "(h1:[^"]+)"', subprocess.run(['go', 'mod', 'download', '-json', own], check=True, capture_output=True, text=True, cwd='/').stdout)[1]
    found = [(*own.split('@'), checksum)] + re.findall(r'^\s+(?:mod|dep)\s+(\S+)\s+(\S+)\s+(h1:\S+)', said('go', 'version', '-m', program), re.M)
    return [(name, version, os.path.join(cache, f'{name}@{version}'), checksum) for name, version, checksum in found]


def papers(parts, build, packages, python):
    built = os.path.join(build, 'app-libraries')
    sdl, fluid, xz = (library(name) for name in ('sdl', 'fluid', 'xz'))
    gcem_folder, *gcem_source = gcem(built, fluid[0])
    sdl_source = os.path.join(built, sdl[0], 'src')
    ours = not os.path.exists(os.path.join(parts, 'compiler/lib'))  # our own compiler is two programs without libraries
    llvm, llvm_headers = ('kit/third_party/llvm/out/licences',) * 2 if ours else (f'{BREW}/llvm@22', f'{BREW}/llvm@22/include/llvm/Support')
    go = said('go', 'env', 'GOROOT').strip()
    go_text = next((p for p in (f'{go}/LICENSE', f'{go}/../LICENSE') if os.path.isfile(p)), f'{go}/LICENSE')
    unarc, *needed = go_modules(os.path.join(parts, 'tools/unarc'))
    inno, inno_commit, inno_version = innoextract(build)
    farc, farc_commit, farc_sha, farc_url = tool_source('farc', build)
    balrogg, balrogg_commit, balrogg_sha, balrogg_url = tool_source('balrogg', build)
    seven, ours_too, unpacked = formula('sevenzip'), unpackers(), os.path.join(build, 'app-unpackers')

    def dist(pattern):
        return next(iter(glob.glob(pattern)), pattern)

    unpacking = [Text('About these programs', say='Homeport opens packages with these programs. Each is a program of its own, passed on unchanged '
                      'but for where it looks for its libraries. Only innoextract and go-unarc are changed: Homeport mends faults in the first and adds a '
                      'compression to the second. The changes are in app/innoextract and app/prec in its source. Source-code.txt says where the source of each is.'),
                 Text(f'innoextract {inno_version}, changed by Homeport', f'{inno}/LICENSE'),
                 Text('Text conversion from SFML, in innoextract', f'{OURS}/SFML.txt')]
    unpacking += [Text(f'Boost {ours_too["boost"][0]}, in innoextract', f'{unpacked}/boost/LICENSE_1_0.txt'),
                  Text('liblzma, in innoextract', os.path.join(built, xz[0], 'COPYING.0BSD'))]
    unpacking += [Text(f'7-Zip {seven[0]}, {file}', f'{BREW}/sevenzip/{file}') for file in ('License.txt', 'copying.txt')]
    unpacking += [Text(f'unar and lsar {ours_too["unar"][0]}', f'{unpacked}/XADMaster/LICENSE'), Text('UniversalDetector, in unar', f'{unpacked}/UniversalDetector/LICENSE'),
                  Text('Parts of others in unar', f'{OURS}/unar-parts.txt'), Text('WavPack in unar', f'{OURS}/WavPack.txt'),
                  Text(f'unshield {ours_too["unshield"][0]}', f'{unpacked}/unshield/LICENSE'), Text('MD5 in unshield', f'{unpacked}/unshield/lib/md5/md5.h', word='RSA Data Security')]
    unpacking += [Text(f'go-unarc {unarc[1]} (GPL version 2)', f'{unarc[2]}/LICENSE'), Text('Go, whose runtime is in go-unarc', go_text)]
    unpacking.append(Text('zlib 1.2.11, in go-unarc', f'{unpacked}/boost/libs/iostreams/test/zlib-1.2.11/zlib.h', word='Permission is granted'))
    unpacking += [Text(f'{name} {version}, in go-unarc', f'{folder}/LICENSE') for name, version, folder, _ in needed]
    unpacking += [Text('farc (MIT)', f'{farc}/LICENSE-MIT'), Text('farc (Apache License 2.0)', f'{farc}/LICENSE-APACHE'),
                  Text('Brotli static dictionary, in farc', f'{farc}/BROTLI-LICENSE'),
                  Text('balrogg 1.5 (GPL version 3), in cls-fogg.dylib', f'{balrogg}/COPYING')]
    unpacking.append(Text('sfextract (MIT)', dist(f'{parts}/packages/sfextract-*.dist-info/LICENCE.md')))

    def where(title, found):
        return f'{title}\n' + '\n'.join(f'    {address}\n    sha256 {checksum}' for address, checksum in found)

    source = [
        'Homeport carries these programs and libraries under the GNU GPL or LGPL. Their licences give you the right to their source, to '
        'change it, and to use your own copy in place of the one here. This is the exact source of what is in this app. The same archives '
        'lie beside each Homeport at https://github.com/KwaminaWhyte/homeport/releases.',
        where(f'go-unarc {unarc[1]}, GPL version 2 (tools/unarc). Its source is a module of Go, with these others in it:', []) + '\n'.join(
            f'    https://proxy.golang.org/{name}/@v/{version}.zip\n    {checksum}' for name, version, _, checksum in [unarc] + needed),
        where(f'unar and lsar {ours_too["unar"][0]}, LGPL version 2.1 (tools/unar, tools/lsar), with UniversalDetector (LGPL version 2.1) in them',
              ours_too['unar'][1] + ours_too['detector'][1]),
        where(f'7-Zip {seven[0]}, LGPL version 2.1 (tools/7zz), built without its unRAR code', seven[1]),
        where(f'FluidSynth {fluid[0].split("-")[1]}, LGPL version 2.1 (libraries/libfluidsynth.3.dylib, also in each game\'s app), with GCE-Math (Apache License 2.0) in it',
              [fluid[1:], gcem_source]),
        where('balrogg 1.5, GPL version 3 (tools/cls-fogg.dylib), built by app/tools.sh with the code in app/fogg', [(balrogg_url, balrogg_sha)]),
        'Homebrew built 7-Zip from that: https://formulae.brew.sh/formula/sevenzip says how. Homeport\'s own source builds the others: '
        'unar and lsar in app/unpackers.sh, which also has the two small changes that they need to build, go-unarc in app/tools.sh with '
        f'go build -trimpath and the changes in app/prec, and FluidSynth in app/libraries.sh with {fluidsynth_options()}.',
        'Unity Mono runtime, for Unity games from 2018 on: https://github.com/Unity-Technologies/mono, '
        'branch unity-2020.3-mbe at cd43bde1 with kit/third_party/mono/patches/unity-2020.3-mbe.patch, '
        'branch unity-2021.3-mbe at 327211d7 with kit/third_party/mono/patches/unity-2021.3-mbe.patch, branch '
        'unity-2022.3-mbe at 867b7106 with kit/third_party/mono/patches/unity-2022.3-mbe.patch, and branch '
        'unity-6000.0-mbe at e3f5e86f with kit/third_party/mono/patches/unity-6000.0-mbe.patch. The changes only make the '
        'source build with current macOS compilers.',
        'The other tools and libraries for packages ask for no source. It is here all the same:']
    source.append(where('farc, MIT or Apache License 2.0 (tools/farc)', [(farc_url, farc_sha)]))
    source += [where(f'{title} {ours_too[name][0]}', ours_too[name][1]) for name, title in (('boost', 'Boost'), ('unshield', 'unshield'))]
    source.append(f'innoextract {inno_version}, with the changes in app/innoextract in Homeport\'s source\n    https://github.com/crazy-max/innoextract, '
                  f'commit {inno_commit}\n    It is a copy, looked after by others, of https://github.com/dscharrer/innoextract')
    source.append('sfextract: https://github.com/CybercentreCanada/sfextract. It is in this app as source.')

    return [
        ('homeport-and-kit.txt', ['runner', 'runner64', 'icon', 'packages/sfextract_alone.py', 'convert/own/32/msvcp71.dll',
                                   'convert/own/32/msvcp90.dll', 'convert/own/32/mfc71.dll', 'convert/own/32/vcomp90.dll'], [Text('Homeport', 'LICENSE')]),
        ('Source-code.txt', [], [Text('Source code', say='\n\n'.join(source))]),
        ('InputConfig.txt', [], [Text('InputConfig', 'kit/src/dinput/old_pedals.h', word='Copyright')]),  # its licence asks to go with the runner
        ('LLVM-clang-and-lld.txt', ['compiler/bin/*'] + ([] if ours else ['compiler/lib/libLLVM.dylib', 'compiler/lib/libclang-cpp.dylib', 'compiler/lib/liblld*.dylib']), [
            Text('LLVM, clang and lld', f'{llvm}/LICENSE.TXT'), Text('Regular expressions in LLVM', f'{OURS}/LLVM-regex.txt'),
            Text('Unicode conversion in LLVM', f'{llvm_headers}/ConvertUTF.h', word='Unicode, Inc.'),
            Text('xxHash in LLVM', f'{llvm_headers}/xxhash.h', word='Yann Collet')]),
        *([] if ours else [('zstd.txt', ['compiler/lib/libzstd.1.dylib'], [Text('zstd', f'{BREW}/zstd/LICENSE')])]),
        ('Capstone.txt', ['packages/capstone'], [Text('Capstone', dist(f'{packages}/capstone-*.dist-info/LICENSE.TXT'))]),
        ('pefile.txt', ['packages/pefile.py', 'packages/ordlookup'], [Text('pefile', dist(f'{packages}/pefile-*.dist-info/LICENSE'))]),
        ('dnfile.txt', ['packages/dnfile'], [Text('dnfile', dist(f'{packages}/dnfile-*.dist-info/licenses/LICENSE'))]),
        ('Mono.txt', ['mono/*/libmonoboehm-2.0.1.dylib'], [Text('Unity Mono runtime', 'kit/third_party/mono/out/Mono-license.txt')]),
        # The program python3 holds the others. libedit, ncurses and zlib are macOS's own.
        ('Python.txt', ['python/bin/python3', 'python/lib/*'], [
            Text('Python', f'{python}/lib/python3.10/LICENSE.txt'), Text('Parts of others in Python', f'{OURS}/Python-parts.txt'),
            Text('OpenSSL', f'{OURS}/OpenSSL.txt'), Text('SQLite', say='SQLite is in the public domain: https://sqlite.org/copyright.html'),
            Text('bzip2', f'{OURS}/bzip2.txt'), Text('liblzma', os.path.join(built, xz[0], 'COPYING.0BSD')), Text('expat', f'{OURS}/expat.txt'),
            Text('libffi', f'{OURS}/libffi.txt'), Text('mpdecimal', f'{OURS}/mpdecimal.txt'), Text('libuuid', f'{OURS}/libuuid.txt')]),
        ('SDL3.txt', ['libraries/libSDL3.0.dylib'], [
            Text('SDL3', os.path.join(built, sdl[0], 'LICENSE.txt')), Text('yuv2rgb in SDL3', f'{sdl_source}/video/yuv2rgb/LICENSE'),
            Text('HIDAPI in SDL3', f'{sdl_source}/hidapi/LICENSE-bsd.txt'), Text('Mathematics in SDL3', f'{sdl_source}/libm/e_atan2.c', word='Sun Microsystems'),
            Text('stb_image in SDL3', f'{sdl_source}/video/stb_image.h', word='Sean Barrett\nPermission'),
            Text('Headers of the Khronos Group in SDL3', f'{sdl_source}/video/khronos/KHR/khrplatform.h', word='Khronos Group')]),
        ('FluidSynth.txt', ['libraries/libfluidsynth.3.dylib'], [
            Text('FluidSynth', os.path.join(built, fluid[0], 'LICENSE')), Text('GCE-Math in FluidSynth', f'{gcem_folder}/LICENSE'),
            Text('Notice of GCE-Math', f'{gcem_folder}/NOTICE.txt')]),
        ('liblzma.txt', [], [Text('liblzma', os.path.join(built, xz[0], 'COPYING.0BSD'))]),  # in the runner
        ('Direct3D.txt', ['libraries/libdxvk_d3d8.dylib', 'libraries/libdxvk_d3d9.dylib', 'libraries/libdxvk_dxgi.dylib', 'libraries/libdxvk_d3d11.dylib',
                          'libraries/libMoltenVK.dylib'], [
            Text('DXVK and MoltenVK', 'kit/third_party/dxvk/out/Direct3D-licences.txt'),
            Text('SPIRV-Cross and SPIRV-Tools in MoltenVK', say='Both are under the Apache License 2.0, as MoltenVK is. Its text is above.'),
            Text('cereal in MoltenVK', f'{OURS}/cereal.txt')]),
        ('Direct3D-3-to-7.txt', ['libraries/libdxvk_ddraw.dylib'], [Text('D7VK', 'kit/third_party/d7vk/out/D7VK-licences.txt')]),
        ('Direct3D-12.txt', ['libraries/libdxil-spirv.dylib'], [Text('dxil-spirv', 'kit/third_party/d3d12/out/Direct3D-12-licences.txt')]),
        ('Cpp-library.txt', ['convert/own/*/msvcp140.dll'], [
            Text('The C++ library, made by Homeport from the source of Microsoft\'s STL', 'kit/third_party/cpp/out/LICENSE.txt'),
            Text('Notice of that source', 'kit/third_party/cpp/out/NOTICE.txt')]),
        ('Liberation-fonts.txt', ['rr95data/FONTS'], [Text('Liberation fonts', 'kit/assets/FONTS/LICENSE-Liberation.txt')]),
        ('Unpacking-tools.txt', ['tools/innoextract', 'tools/7zz', 'tools/unar', 'tools/lsar', 'tools/unshield', 'tools/unarc', 'tools/farc',
                                 'tools/cls-fogg.dylib', 'packages/sfextract', 'packages/sfextract-*.dist-info'], unpacking),
    ]


def main(parts, build, packages, python):
    os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
    files, wrong = gather(papers(parts, build, packages, python), parts)
    if wrong:
        print('The app cannot be passed on without its licence texts:', *wrong, sep='\n  ', file=sys.stderr)
        return 1
    os.makedirs(os.path.join(parts, 'licences'), exist_ok=True)
    for name, text in files.items():
        with open(os.path.join(parts, 'licences', name), 'w', encoding='utf-8') as f:
            f.write(text)
    return 0


if __name__ == '__main__':
    sys.exit(main(*map(os.path.abspath, sys.argv[1:5])))
