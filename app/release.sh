#!/usr/bin/env bash
# release.sh check | build | publish: makes a Homeport for others. docs/releasing.md has the whole way.
#   check    says what is not ready: version, notes, changelog, tag, and whether GitHub has this commit
#   build    checks, builds and tests the app, and puts it with its sources and notes into build/release/<version>/
#   publish  puts exactly those files on GitHub, as a preview, and compares the checksum that GitHub gives for the app
set -euo pipefail
cd "$(dirname "$0")/.."
repo=KwaminaWhyte/homeport version=$(< app/version.txt)
tag=v$version notes=docs/releases/$version.md out=build/release/$version zip=Homeport-$version.zip
python=${PYTHON:-$PWD/.venv/bin/python}

check() {
    local wrong=0
    no() { echo "not ready: $*" >&2; wrong=1; }
    [[ $(git remote get-url origin 2> /dev/null) == *"$repo"* ]] || no "releases are made from the public repository, $repo"
    [[ -z $(git status --porcelain) ]] || no "there are changes that are not committed"
    git fetch -q --tags origin
    [[ $(git rev-parse HEAD) == $(git rev-parse origin/main) ]] || no "this commit is not the newest one of main on GitHub"
    local newest; newest=$(git tag -l 'v*' | sed -E 's/^v//; s/-.*//' | sort -V | tail -1)
    if git rev-parse -q --verify "refs/tags/$tag" > /dev/null; then no "$tag is out already: raise app/version.txt"
    elif [[ $(printf '%s\n' "$newest" "$version" | sort -V | tail -1) != "$version" ]]; then no "$version is older than $newest, which is out"; fi
    [[ -s $notes ]] || no "$notes, what people read beside the download, is missing"
    local first; first=$(grep -m1 '^## ' CHANGELOG.md)
    [[ $first == "## $version,"* ]] || no "CHANGELOG.md begins with '$first' and not with '## $version, <date>'"
    if [[ $wrong != 0 ]]; then exit 1; fi
    echo "$version is ready"
}

case ${1:-} in
check) check ;;
build)
    check
    if [[ -e $out ]]; then echo "$out is there already: look at it, and move it away" >&2; exit 1; fi
    HOMEPORT_RELEASE=1 app/build.sh build "$python"
    app/tests/run.sh build/Homeport.app games/skifree/ski32.exe
    plist=build/Homeport.app/Contents/Info.plist
    [[ $(plutil -extract CFBundleShortVersionString raw "$plist") == "$version" ]]
    [[ $(plutil -extract HomeportCommit raw "$plist") == "$(git rev-parse --short=7 HEAD)" ]]
    if plutil -extract HomeportDevelopment raw "$plist" > /dev/null 2>&1; then echo "this is a development build" >&2; exit 1; fi
    mkdir -p "$out.part/sources"
    ditto -c -k --keepParent build/Homeport.app "$out.part/$zip"
    "$python" -B app/source_archives.py build/Homeport.app build "$out.part/sources"
    sum=$(shasum -a 256 "$out.part/$zip" | cut -d' ' -f1)
    { cat "$notes"; printf '\n\nBuilt from commit %s.\n\nSHA-256 of %s: `%s`\n' "$(git rev-parse HEAD)" "$zip" "$sum"; } > "$out.part/notes.md"
    mv "$out.part" "$out"
    du -sh "$out/$zip" "$out/sources"
    ;;
publish)
    check
    grep -q "$(git rev-parse HEAD)" "$out/notes.md" || { echo "$out was built from another commit" >&2; exit 1; }
    sum=$(shasum -a 256 "$out/$zip" | cut -d' ' -f1)
    grep -q "$sum" "$out/notes.md" || { echo "$out/$zip is not the file that was built" >&2; exit 1; }
    gh release create "$tag" --repo "$repo" --target "$(git rev-parse HEAD)" --title "Homeport $version preview" --prerelease --notes-file "$out/notes.md" "$out/$zip" "$out"/sources/*
    # GitHub says itself what it received. A connection that breaks here does not undo the release: ask again.
    for try in 1 2 3 4 5; do
        there=$(gh api "repos/$repo/releases/tags/$tag" --jq ".assets[] | select(.name == \"$zip\") | .digest" || true)
        if [[ -n $there ]]; then break; fi
        sleep 10
    done
    [[ $there == "sha256:$sum" ]] || { echo "GitHub has '$there' for $zip, and it was built as sha256:$sum: look at the release" >&2; exit 1; }
    git fetch -q --tags origin
    echo "$tag is out, and GitHub has the file that was built. Now: site/publish.sh, and raise app/version.txt"
    ;;
*) sed -n '2,5s/^# //p' "$0" >&2; exit 2 ;;
esac
