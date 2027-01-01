#!/usr/bin/env bash
# tools.sh <parts folder>: the free tools that peel.py opens packages with, in <parts folder>/tools, so that nobody has to install them.
# They are programs of their own, run by Homeport and not part of it. app/licences.py, run by parts.sh, gathers their licences and says where their sources are.
set -euo pipefail
PATH=$HOME/.cargo/bin:$PATH
# unar, lsar, unshield and the Boost in innoextract are from app/unpackers.sh, liblzma from app/libraries.sh.
parts=$(cd "$1" && pwd) brew=/opt/homebrew/opt
own=$(cd "$parts/../app-unpackers/prefix" && pwd) libraries=$(cd "$parts/../app-libraries/prefix" && pwd)
sfextract=0.0.8 inno=21e1fd97083baf2c1ce41afb547ae6d273f4fcfb unarc=v0.0.0-20261118075555-2236294cc234
farc=3ab222bc15e76434c08d64413d7edbf4e957ebc1 farc_sha=ce0ba85a6ff6c47e4567b06d8782d73e2daa978407299cb9025855aa5ce8392c
balrogg=c7aedca4ba24f0e863343c25aa59296b5033bb5c balrogg_sha=481852a6cd76a906d75680bed9712e7d3797929748a838f63e523b1a43949302
for need in go uv cmake ninja cargo; do
    if ! command -v $need > /dev/null; then echo "missing $need: brew install ${need/cargo/rust}" >&2; exit 1; fi
done
if [[ ! -d $brew/sevenzip ]]; then echo "missing sevenzip: brew install sevenzip" >&2; exit 1; fi
mkdir -p "$parts/tools"
# The released innoextract 1.9 knows no Inno Setup after 6.3 and has faults that a damaged installer can use. This is a copy that is
# looked after, version 1.13.0, at one commit that git checks by its number, with the repairs of ours in app/innoextract: each says there why.
patches=$(cd "$(dirname "$0")/innoextract" && pwd)
made=$parts/../innoextract-${inno:0:12}-$(cat "$patches"/*.patch "$0" "$own/.built" | shasum | cut -c1-12)
if [[ ! -x $made/build/innoextract ]]; then
    rm -rf "$made" && git init -q "$made"
    git -C "$made" fetch -q --depth 1 https://github.com/crazy-max/innoextract "$inno"
    git -C "$made" checkout -q "$inno"
    for patch in "$patches"/*.patch; do git -C "$made" apply --whitespace=nowarn "$patch"; done
    PATH=/opt/homebrew/bin:$PATH cmake --log-level=ERROR -G Ninja -S "$made" -B "$made/build" -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 "-DCMAKE_PREFIX_PATH=$own;$libraries" \
        '-DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew;/usr/local' -DBoost_USE_STATIC_LIBS=ON -DLZMA_USE_STATIC_LIBS=ON \
        "-DCMAKE_CXX_FLAGS=-D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST -ffile-prefix-map=$made/=" > /dev/null
    ninja -C "$made/build" -j "${HOMEPORT_JOBS:-4}" > /dev/null
fi
cp "$made/build/innoextract" "$parts/tools/"
# farc: FreeArc unpacker with FitGirl's CRC and codec chains. The patch keeps its largest LOLZ chunks one at a time,
# so it stays inside Homeport's memory limit. The other patch adds FreeArc's step "lz4".
farcsrc=$parts/../farc-${farc:0:12}
farcstamp=$(cat "$0" "$(dirname "$0")"/farc/*.patch | shasum -a 256 | cut -d' ' -f1)
if [[ ! -f $farcsrc/.built || $(cat "$farcsrc/.built") != "$farcstamp" ]]; then
    rm -rf "$farcsrc" && mkdir -p "$farcsrc"
    "$(dirname "$0")/fetch_source.sh" "$parts/../farc-$farc.tar.gz" "$farc_sha" "https://github.com/Enn3Developer/farc/archive/$farc.tar.gz"
    tar xf "$parts/../farc-$farc.tar.gz" -C "$farcsrc" --strip-components 1
    for patch in "$(dirname "$0")"/farc/*.patch; do patch -p1 -d "$farcsrc" < "$patch" > /dev/null; done
    # farc's .gitignore leaves brotli's RFC 7932 static dictionary out of the tree; it comes from Brotli 1.1.0.
    "$(dirname "$0")/fetch_source.sh" "$farcsrc/crates/farc-core/src/codecs/brotli/dictionary.bin" 20e42eb1b511c21806d4d227d07e5dd06877d8ce7b3a817f378f313653f35c70 \
        https://raw.githubusercontent.com/google/brotli/v1.1.0/c/common/dictionary.bin
    "$(dirname "$0")/fetch_source.sh" "$farcsrc/BROTLI-LICENSE" 3d180008e36922a4e8daec11c34c7af264fed5962d07924aea928c38e8663c94 \
        https://raw.githubusercontent.com/google/brotli/v1.1.0/LICENSE
    (cd "$farcsrc" && RUSTFLAGS="--remap-path-prefix=$farcsrc=/farc --remap-path-prefix=$HOME=/home" cargo build --release --locked > build.log 2>&1) || { tail -40 "$farcsrc/build.log" >&2; exit 1; }
    cp "$farcsrc/target/release/farc" "$farcsrc/farc" # a build by hand in there, without the flags above, changes only the one in target
    echo "$farcstamp" > "$farcsrc/.built"
fi
cp "$farcsrc/farc" "$parts/tools/"
# fogg: fitgirl's Vorbis recompressor. farc loads this as a CLS plug-in, beside itself. balrogg 1.5 is GPLv3; the patch adds memory output.
balroggsrc=$parts/../balrogg-${balrogg:0:12}
foggstamp=$(cat "$0" "$(dirname "$0")/fogg/balrogg-memory.patch" | shasum -a 256 | cut -d' ' -f1)
if [[ ! -f $balroggsrc/.built || $(cat "$balroggsrc/.built") != "$foggstamp" ]]; then
    rm -rf "$balroggsrc" && mkdir -p "$balroggsrc"
    "$(dirname "$0")/fetch_source.sh" "$parts/../balrogg-$balrogg.tar.gz" "$balrogg_sha" "https://github.com/iczelia/balrogg/archive/$balrogg.tar.gz"
    tar xf "$parts/../balrogg-$balrogg.tar.gz" -C "$balroggsrc" --strip-components 1
    patch -p1 -d "$balroggsrc" < "$(dirname "$0")/fogg/balrogg-memory.patch" > /dev/null
    echo "$foggstamp" > "$balroggsrc/.built"
fi
/usr/bin/clang -O2 -target arm64-apple-macos13.0 -ffile-prefix-map=$balroggsrc/=/balrogg/ -I "$balroggsrc/src" -I "$balroggsrc" -dynamiclib \
    -Wl,-install_name,@rpath/cls-fogg.dylib -o "$parts/tools/cls-fogg.dylib" "$(dirname "$0")"/fogg/{fogg_decode,fogg_restore,fogg_cls}.c \
    "$balroggsrc"/src/{comment,common,map,file,rc,archive,model,ogg,vorbis,codec,cm,cmmix,cpu}.c
cp "$own"/bin/{unar,lsar,unshield} "$parts/tools/"
cp -L $brew/sevenzip/libexec/7zz "$parts/tools/"
# go-unarc, with the step "prec" that Homeport adds: app/prec says why and how. It makes zlib streams anew, byte for byte, so it takes the zlib that
# most programs were made with, 1.2.11, and not what macOS has. That one lies in Boost's source, which unpackers.sh got.
unarcsrc=$parts/../go-unarc-$unarc zlib=$parts/../app-unpackers/boost/libs/iostreams/test/zlib-1.2.11 module=github.com/n0madic/go-unarc
unarcstamp=$(cat "$0" "$(dirname "$0")"/prec/{prec.go,go-unarc.patch} | shasum -a 256 | cut -d' ' -f1)
if [[ ! -x $unarcsrc/unarc || $(cat "$unarcsrc/.built" 2> /dev/null) != "$unarcstamp" ]]; then
    rm -rf "${unarcsrc:?}"
    cp -R "$(cd / && go mod download -json "$module@$unarc" | sed -n 's/^[[:space:]]*"Dir": "\(.*\)",*$/\1/p')" "$unarcsrc"
    chmod -R u+w "$unarcsrc"
    patch -s -p1 -d "$unarcsrc" < "$(dirname "$0")/prec/go-unarc.patch"
    mkdir "$unarcsrc/internal/codec/prec"
    cp "$(dirname "$0")/prec/prec.go" "$zlib"/{adler32,crc32,deflate,trees,zutil}.c "$zlib"/{crc32,deflate,gzguts,trees,zconf,zlib,zutil}.h "$unarcsrc/internal/codec/prec/"
    (cd "$unarcsrc" && CGO_ENABLED=1 CC=/usr/bin/clang MACOSX_DEPLOYMENT_TARGET=13.0 go build -trimpath -buildvcs=false -o unarc ./cmd/unarc)
    echo "$unarcstamp" > "$unarcsrc/.built"
fi
cp "$unarcsrc/unarc" "$parts/tools/"
uv pip install --quiet --no-deps --python "$(uv python find --managed-python --no-project 3.10)" --target "$parts/packages" "sfextract==$sfextract"
rm -rf "$parts/packages/bin" "$parts/packages/.lock"
cat > "$parts/tools/sfextract" <<'SH'
#!/bin/sh
parts=$(cd "$(dirname "$0")/.." && pwd)
exec "$parts/python/bin/python3" -I -B "$parts/packages/sfextract_alone.py" "$@"
SH
cat > "$parts/packages/sfextract_alone.py" <<'PY'
# confined.py starts this without the shell before it.
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from sfextract.main import main
sys.exit(main())
PY
chmod -R u+w "$parts/tools"
chmod 755 "$parts/tools"/*

# None needs a library but the system's.
for file in "$parts"/tools/*; do
    if ! file -b "$file" | grep -q Mach-O; then continue; fi
    if otool -L "$file" | tail -n +2 | awk '{print $1}' | grep -vE '^/(usr/lib|System)/|^@(rpath|loader_path)/'; then echo "$file needs the library above" >&2; exit 1; fi
    codesign --force --sign - "$file" 2> /dev/null
done
