#!/usr/bin/env bash
# tools.sh <parts folder>: the free tools that peel.py opens packages with, in <parts folder>/tools, so that nobody has to install them.
# They are programs of their own, run by Homeport and not part of it. app/licences.py, run by parts.sh, gathers their licences and says where their sources are.
set -euo pipefail
parts=$(cd "$1" && pwd) brew=/opt/homebrew/opt
sfextract=0.0.8 inno=21e1fd97083baf2c1ce41afb547ae6d273f4fcfb unarc=v0.0.0-20261118075555-2236294cc234
for need in go uv cmake ninja; do
    if ! command -v $need > /dev/null; then echo "missing $need: brew install $need" >&2; exit 1; fi
done
for formula in boost xz sevenzip unar unshield; do
    if [[ ! -d $brew/$formula ]]; then echo "missing $formula: brew install $formula" >&2; exit 1; fi
done
mkdir -p "$parts/tools/lib"
# The released innoextract 1.9 knows no Inno Setup after 6.3 and has faults that a damaged installer can use. This is a copy that is
# looked after, version 1.13.0, at one commit that git checks by its number, with the repairs of ours in app/innoextract: each says there why.
patches=$(cd "$(dirname "$0")/innoextract" && pwd)
made=$parts/../innoextract-${inno:0:12}-$(cat "$patches"/*.patch | shasum | cut -c1-12)
if [[ ! -x $made/build/innoextract ]]; then
    rm -rf "$made" && git init -q "$made"
    git -C "$made" fetch -q --depth 1 https://github.com/crazy-max/innoextract "$inno"
    git -C "$made" checkout -q "$inno"
    for patch in "$patches"/*.patch; do git -C "$made" apply --whitespace=nowarn "$patch"; done
    PATH=/opt/homebrew/bin:$PATH cmake --log-level=ERROR -G Ninja -S "$made" -B "$made/build" -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_CXX_FLAGS=-D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST > /dev/null
    ninja -C "$made/build" -j "${HOMEPORT_JOBS:-4}" > /dev/null
fi
cp "$made/build/innoextract" "$parts/tools/"
cp -L $brew/unar/bin/{unar,lsar} $brew/unshield/bin/unshield $brew/sevenzip/libexec/7zz "$parts/tools/"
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

# Their libraries come along, and those libraries' own, until nothing is left on this Mac.
found=1
while [[ $found == 1 ]]; do
    found=0
    for file in "$parts"/tools/* "$parts"/tools/lib/*; do
        if [[ ! -f $file ]] || ! file -b "$file" | grep -q Mach-O; then continue; fi
        while read -r needs; do
            name=$(basename "$needs")
            if [[ ! -f $parts/tools/lib/$name ]]; then
                for from in "$needs" $brew/{unshield,boost,xz,zstd,openssl@4}/lib/"$name"; do
                    if [[ -f $from ]]; then break; fi
                done
                cp -L "$from" "$parts/tools/lib/$name"
                chmod u+w "$parts/tools/lib/$name"
                found=1
            fi
            if [[ $file == */lib/* ]]; then to=@loader_path/$name; else to=@loader_path/lib/$name; fi
            if [[ $needs != "$to" ]]; then install_name_tool -change "$needs" "$to" "$file" 2> /dev/null; fi
        done < <(otool -L "$file" | tail -n +2 | awk '{print $1}' | grep -E '^/opt/homebrew|^@rpath|^@loader_path' || true)
        if [[ $file == *.dylib ]]; then install_name_tool -id "@loader_path/$(basename "$file")" "$file" 2> /dev/null; fi
        codesign --force --sign - "$file" 2> /dev/null
    done
done
