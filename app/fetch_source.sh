#!/usr/bin/env bash
# fetch_source.sh <file> <checksum> <address>
# Gets the file, unless it is there with that checksum. What a lost connection leaves is thrown away and asked for again, and the
# file has its name only when it is whole.
set -euo pipefail
file=${1:?} sum=${2:?} address=${3:?}
whole() { [[ -f $1 && $(shasum -a 256 < "$1" | cut -d' ' -f1) == "$sum" ]]; }

if whole "$file"; then exit 0; fi
for try in 1 2 3; do
    rm -f "$file.part"
    if curl -fL --retry 3 --connect-timeout 30 "$address" -o "$file.part" && whole "$file.part"; then
        mv -f "$file.part" "$file"
        exit 0
    fi
    echo "$address did not come whole (try $try of 3)" >&2
    sleep "${FETCH_WAIT:-5}"
done
rm -f "$file.part"
echo "$address could not be fetched, or is not the file it was: its checksum should be $sum" >&2
exit 1
