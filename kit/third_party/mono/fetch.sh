#!/usr/bin/env bash
# fetch.sh [year ...]
# Fetches Unity's Mono at the commit of each Unity year (2020.3, 2021.3, 2022.3 and 6000.0 if none is named), with the submodules that the runtime is
# built from, and applies our patch. See NOTES.md. Nothing fetched here is ever committed.
set -euo pipefail
cd "$(dirname "$0")"

[ $# -gt 0 ] || set -- 2020.3 2021.3 2022.3 6000.0
for year; do
    case $year in
    2020.3) commit=cd43bde125114470b0199699e8d348615186c1c1 ;;
    2021.3) commit=327211d7f29f5628582ac7962d97aee9db8d63ec ;;
    2022.3) commit=867b7106f74fbda1219fdbcfb62669e3137e7668 ;;
    6000.0) commit=e3f5e86f047452d5ae757c195490df0059418621 ;;
    *) echo "no Mono is known for Unity $year" >&2; exit 1 ;;
    esac
    rm -rf "upstream/${year:?}"
    git init -q "upstream/$year"
    git -C "upstream/$year" fetch -q --depth 1 https://github.com/Unity-Technologies/mono "$commit"
    git -C "upstream/$year" -c advice.detachedHead=false checkout -q FETCH_HEAD
    git -C "upstream/$year" submodule update -q --init --depth 1 external/bdwgc external/corefx
    git -C "upstream/$year/external/bdwgc" submodule update -q --init --depth 1
    git -C "upstream/$year" apply --whitespace=nowarn "$PWD/patches/unity-$year-mbe.patch"
    # Mono's configure would get its twenty other submodules, LLVM among them, wherever it finds this.
    rm -rf "upstream/$year/.git"
    echo "fetched Mono for Unity $year"
done
