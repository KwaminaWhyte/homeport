#!/usr/bin/env python3
"""fill.py <releases.json> <index.html>: writes the newest release into the page: its version, date, size and download.

releases.json is GitHub's own list. The page is left alone, and this fails, when there is no release with a Homeport in it."""
import datetime, json, re, sys


def newest(releases):
    """Previews count: all of them are, before 1.0. Drafts do not."""
    out = []
    for release in releases:
        version = re.match(r'v(\d+)\.(\d+)\.(\d+)', release['tag_name'])
        app = next((a for a in release['assets'] if re.fullmatch(r'Homeport-[\w.-]+\.zip', a['name'])), None)
        if version and app and not release['draft']:
            out.append((tuple(int(n) for n in version.groups()), release['published_at'], app))
    if not out:
        raise ValueError('no release on GitHub has a Homeport in it')
    number, date, app = max(out, key=lambda found: found[:2])
    day = datetime.date.fromisoformat(date[:10])
    return {'version': '.'.join(map(str, number)), 'date': f'{day.day} {day:%B %Y}', 'size': str(round(app['size'] / 1e6)), 'download': app['browser_download_url']}


def fill(page, words):
    for name, value in words.items():
        if '{{' + name + '}}' not in page:
            raise ValueError(f'the page has no place for the {name}')
        page = page.replace('{{' + name + '}}', value)
    if '{{' in page:
        raise ValueError('the page asks for more than is known: ' + ', '.join(re.findall(r'{{.*?}}', page)))
    return page


if __name__ == '__main__':
    with open(sys.argv[1], encoding='utf-8') as f:
        found = newest(json.load(f))
    with open(sys.argv[2], encoding='utf-8') as f:
        filled = fill(f.read(), found)
    with open(sys.argv[2], 'w', encoding='utf-8') as f:
        f.write(filled)
    print(f"the page names Homeport {found['version']}, {found['date']}")
