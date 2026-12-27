#!/usr/bin/env bash
# compile_rc.sh <llvm-rc> <kit include folder> <script.rc> <out.res> <compiler> [compiler options...]
# llvm-rc's own preprocessing finds no system headers and takes no overlay, so the C compiler does that part.
# Windows file names in the script get forward slashes. Statements that name a file have two words before it.
set -euo pipefail
export LC_ALL=C
rc=$1 include=$2 script=$3 out=$4
shift 4
"$@" -E -x c -DRC_INVOKED -w -I"$include" "$script" -o "$out.i"
sed -E -i.bak '/^[^#"]*[^[:space:]"]+[[:space:]]+[A-Za-z_]+[[:space:]]+"[^",]*"[[:space:]]*$/s,\\+,/,g' "$out.i"
# Microsoft's compiler takes the whole part of a version number such as 1040158.00, and its low 16 bits.
sed -E -i.bak '/^[[:space:]]*(FILE|PRODUCT)VERSION/s/([0-9]+)(\.[0-9]+)?/(\1 \& 0xFFFF)/g' "$out.i"
# A full path would look like an option, which starts with a slash.
cd "$(dirname "$out")"
# Icons and pictures are looked for in the include folders too.
folders=()
while (($#)); do
    if [[ $1 == -I ]]; then folders+=(/I "$2"); shift; fi
    shift
done
"$rc" /nologo /no-preprocess /C 1252 /I "$(dirname "$script")" "${folders[@]}" /FO "$(basename "$out")" "$(basename "$out.i")"
