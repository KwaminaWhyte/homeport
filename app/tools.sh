#!/usr/bin/env bash
# tools.sh <parts folder>: the free tools that peel.py opens packages with, in <parts folder>/tools, so that nobody has to install them.
# They are programs of their own, run by Homeport and not part of it. licences/Unpacking-tools.txt says where their sources are.
set -euo pipefail
parts=$(cd "$1" && pwd) brew=/opt/homebrew/opt
sfextract=0.0.8 unarc=v0.0.0-20261118075555-2236294cc234
for need in go uv; do
    if ! command -v $need > /dev/null; then echo "missing $need: brew install $need" >&2; exit 1; fi
done
for formula in innoextract sevenzip unar unshield; do
    if [[ ! -d $brew/$formula ]]; then echo "missing $formula: brew install $formula" >&2; exit 1; fi
done
mkdir -p "$parts/tools/lib" "$parts/licences"
cp -L $brew/innoextract/bin/innoextract $brew/unar/bin/{unar,lsar} $brew/unshield/bin/unshield $brew/sevenzip/libexec/7zz "$parts/tools/"
GOBIN=$parts/tools go install "github.com/n0madic/go-unarc/cmd/unarc@$unarc" 2> /dev/null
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

{
    echo 'Homeport opens packages with these programs. Each is a program of its own, passed on unchanged but for where it looks for its libraries.'
    for formula in innoextract sevenzip unar unshield boost xz zstd openssl@4; do
        version=$(basename "$(readlink -f $brew/$formula)")
        echo; echo "==== $formula $version: source and build recipe at https://formulae.brew.sh/formula/$formula ===="
        for text in $brew/$formula/{LICENSE,LICENSE.txt,License.txt,copying.txt,COPYING,COPYING.0BSD}; do
            if [[ -f $text ]]; then cat "$text"; fi
        done
    done
    echo; echo "==== go-unarc $unarc (GPL version 2): source at https://github.com/n0madic/go-unarc ===="
    cat "$(go env GOMODCACHE)/github.com/n0madic/go-unarc@$unarc/LICENSE"
    echo; echo "==== sfextract $sfextract (MIT): source at https://github.com/CybercentreCanada/sfextract ===="
    cat "$parts"/packages/sfextract-*.dist-info/LICENCE.md
} > "$parts/licences/Unpacking-tools.txt"
