#!/usr/bin/env bash
# stamp_version.sh <Info.plist>: writes Homeport's version into it. The number stands in app/version.txt and nowhere else: see docs/releasing.md.
# Every build that is not a release (HOMEPORT_RELEASE=1, set by app/release.sh) also says which commit it is from.
set -euo pipefail
plist=${1:?} here=$(cd "$(dirname "$0")" && pwd)
version=$(< "$here/version.txt")
if [[ ! $version =~ ^(0|[1-9][0-9]*)\.([0-9]|[1-9][0-9])\.([0-9]|[1-9][0-9])$ ]]; then echo "app/version.txt should hold a version such as 0.1.2, and holds: $version" >&2; exit 1; fi
number=$((BASH_REMATCH[1] * 10000 + BASH_REMATCH[2] * 100 + BASH_REMATCH[3])) # macOS wants one that only grows
plutil -replace CFBundleShortVersionString -string "$version" "$plist"
plutil -replace CFBundleVersion -string "$number" "$plist"
commit=$(git -C "$here" rev-parse --short=7 HEAD 2> /dev/null || echo "")
if [[ -n $commit && -n $(git -C "$here" status --porcelain --untracked-files=no) ]]; then commit+=", changed"; fi
if [[ -n $commit ]]; then plutil -replace HomeportCommit -string "$commit" "$plist"; fi
if [[ ${HOMEPORT_RELEASE:-} != 1 ]]; then plutil -replace HomeportDevelopment -bool true "$plist"; fi
