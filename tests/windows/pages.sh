#!/bin/sh
# pages.sh program home page: runs pages.cpp in a folder with names that its page lacks, or that are kept in two parts.
set -e
beside=$(dirname "$1")
rm -rf "$2" "$beside/marked" "$beside/strange"
mkdir -p "$2/Library/Application Support" "$beside/marked" "$beside/strange/$(printf '\340\270\201x\340\270\202')"
echo note > "$beside/strange/$(printf '\340\270\201x\340\270\202')/note.txt"
case $3 in # a letter and its mark
932) echo > "$beside/marked/$(printf '\343\201\213\343\202\231').txt" ;;
1251) echo > "$beside/marked/$(printf '\320\270\314\206').txt" ;;
esac
HOME=$2 "$1" --clock virtual
