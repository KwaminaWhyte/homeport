#!/usr/bin/env bash
# run.sh <work folder> <runs> <Inno Setup installer>...: damages copies of real installers in many ways and gives them to the innoextract of
# app/tools.sh, built with checks of its memory. Ends with 1 when it reports a fault, hangs or is killed.
# The same is done first, with fewer runs, to innoextract without the repairs in app/innoextract. When no fault shows there, the test
# proves nothing, and it ends with 2. Run it again when the commit in app/tools.sh or a repair changes.
# The installers must be free to open and not locked; no program in them runs. Needs what app/tools.sh needs. Takes a few minutes.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
mkdir -p "$1"
work=$(cd "$1" && pwd) runs=$2
shift 2
inno=$(sed -n 's/.* inno=\([0-9a-f]\{40\}\) .*/\1/p' "$root/app/tools.sh")
checks='-D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_EXTENSIVE -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer'
if [[ ! -d $work/source ]]; then
    git init -q "$work/source.part"
    git -C "$work/source.part" fetch -q --depth 1 https://github.com/crazy-max/innoextract "$inno"
    mv "$work/source.part" "$work/source"
fi
for kind in plain mended; do
    rm -rf "${work:?}/$kind"
    git init -q "$work/$kind"
    git -C "$work/$kind" fetch -q --depth 1 "$work/source" "$inno"
    git -C "$work/$kind" checkout -q "$inno"
    if [[ $kind == mended ]]; then
        for patch in "$root"/app/innoextract/*.patch; do git -C "$work/$kind" apply --whitespace=nowarn "$patch"; done
    fi
    git -C "$work/$kind" apply --whitespace=nowarn "$here/hooks.patch"
    PATH=/opt/homebrew/bin:$PATH cmake --log-level=ERROR -G Ninja -S "$work/$kind" -B "$work/$kind/build" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DUSE_LTO=OFF \
        "-DCMAKE_CXX_FLAGS=$checks" -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=address,undefined > /dev/null
    nice ninja -C "$work/$kind/build" -j "${HOMEPORT_JOBS:-4}" > /dev/null
done
echo "== without the repairs"
if python3 -B "$here/damage.py" "$work/plain/build/innoextract" $((runs / 4)) "$@"; then
    echo "no fault shows without the repairs either: this test proves nothing" >&2
    exit 2
elif [[ $? != 1 ]]; then exit 2; fi
echo "== with the repairs"
python3 -B "$here/damage.py" "$work/mended/build/innoextract" "$runs" "$@"
