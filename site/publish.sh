#!/usr/bin/env bash
# publish.sh [folder]: puts the site and the list of how games run in a folder, and without one also on GitHub Pages.
# It goes on the gh-pages branch, which has no history, so that this works without GitHub Actions.
set -euo pipefail
cd "$(dirname "$0")/.."
repo=KwaminaWhyte/homeport
work=$(mktemp -d)
trap 'rm -r "$work"' EXIT
mkdir "$work/site"
cp site/*.{html,webp,png,mp4} "$work/site/"
touch "$work/site/.nojekyll"
# The page names the newest release, whatever app/version.txt says by now.
gh api "repos/$repo/releases?per_page=20" > "$work/releases.json"
python3 -B site/fill.py "$work/releases.json" "$work/site/index.html"
python3 -B tests/python/test_games_list.py
python3 -B tests/python/test_site.py
gh api --paginate "repos/$repo/issues?state=all&per_page=100" --jq '.[] | {number, state_reason, created_at, body, pull_request, user:{id:.user.id}, labels:[.labels[].name]}' > "$work/issues.jsonl"
python3 -B tools/games_list/build.py "$work/issues.jsonl" "$work/site/games"
if [[ -n ${1:-} ]]; then
    mkdir -p "$1"
    cp -R "$work/site/." "$1/"
    exit
fi
name=$(git config user.name) email=$(git config user.email) from=$(git rev-parse --short HEAD) to=$(git remote get-url origin)
cd "$work/site"
git init -q -b gh-pages
git add -A
git -c "user.name=$name" -c "user.email=$email" commit -q -m "The site, from $from"
git push -q --force "$to" gh-pages
echo "published from $from"
