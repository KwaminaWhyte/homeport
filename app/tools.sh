#!/usr/bin/env bash
# tools.sh <parts folder>: the free tools that peel.py opens packages with, in <parts folder>/tools, so that nobody has to install them.
# They are programs of their own, run by Homeport and not part of it. app/licences.py, run by parts.sh, gathers their licences and says where their sources are.
set -euo pipefail
# unar, lsar, unshield and the Boost in innoextract are from app/unpackers.sh, liblzma from app/libraries.sh.
parts=$(cd "$1" && pwd) brew=/opt/homebrew/opt
own=$(cd "$parts/../app-unpackers/prefix" && pwd) libraries=$(cd "$parts/../app-libraries/prefix" && pwd)
sfextract=0.0.8 inno=21e1fd97083baf2c1ce41afb547ae6d273f4fcfb unarc=v0.0.0-20261118075555-2236294cc234
for need in go uv cmake ninja; do
    if ! command -v $need > /dev/null; then echo "missing $need: brew install $need" >&2; exit 1; fi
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
cp "$own"/bin/{unar,lsar,unshield} "$parts/tools/"
cp -L $brew/sevenzip/libexec/7zz "$parts/tools/"
GOBIN=$parts/tools go install -trimpath "github.com/n0madic/go-unarc/cmd/unarc@$unarc" 2> /dev/null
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
    if otool -L "$file" | tail -n +2 | awk '{print $1}' | grep -vE '^/(usr/lib|System)/'; then echo "$file needs the library above" >&2; exit 1; fi
    codesign --force --sign - "$file" 2> /dev/null
done
