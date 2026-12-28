#!/usr/bin/env python3
# Copyright 2026 Sercan Firat, Nivogli. Apache-2.0, see LICENSE-APACHE beside this file.
# From https://github.com/nivogli/nivovk (compat/build.py). Changed for Homeport: other fields and ratings, games are told
# apart by their program, notes are shown, text is cleaned as well as escaped, and the page is new.
"""Makes the public list of how games run (games.json, and index.html for people) from this repository's issues.

    build.py <issues.jsonl> <folder for the list>      one GitHub issue a line, as its API gives them

known.json beside this file holds the games that we tested ourselves. A mistake in it stops the build, so that the old list
stays up.

Left out: issues that do not follow the form, those closed as "not planned" and those with the label "hidden". One person
counts once for each game and chip, with their newest report. The text of issues is written by strangers: it is only ever
shown as text, and the only links lead to the issues themselves."""
import html, json, os, re, sys, unicodedata
from datetime import date, datetime, timezone

REPO = 'https://github.com/KwaminaWhyte/homeport'
RATINGS = [('well', 'Runs well'), ('problems', 'Playable with problems'), ('starts', 'Starts but not playable'), ('no', 'Does not start')]
WORDS = dict(RATINGS)
CODES = {words.lower(): code for code, words in RATINGS}
ORDER = [code for code, _ in RATINGS]
FIELDS = {'Game': 'game', 'Rating': 'rating', 'Program': 'exe', 'Chip': 'chip', 'Memory': 'memory', 'macOS': 'macos', 'Homeport': 'homeport', 'Note': 'note'}
KNOWN = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'known.json')
MOST_BODY = 100000


def clean(text, most):
    """One line of plain text: nothing invisible, nothing that turns the text around it, no towers of accents."""
    out, marks = [], 0
    for c in unicodedata.normalize('NFC', text):
        kind = unicodedata.category(c)
        if kind in ('Zl', 'Zp') or c in '\t\n\r':
            c, kind = ' ', 'Zs'
        marks = marks + 1 if kind in ('Mn', 'Me') else 0
        if kind[0] != 'C' and marks <= 2:
            out.append(c)
    text = ' '.join(''.join(out).split())
    return text if len(text) <= most else text[:most - 3].rstrip() + '...'


def key(name):
    """The same game however it is written: letters and digits only."""
    return ''.join(c for c in unicodedata.normalize('NFKD', name).lower() if c.isalnum())


def fields(body):
    """What stands under each of the form's headings. The first heading of a name counts, and the note comes last."""
    found, now = {}, None
    for line in body[:MOST_BODY].replace('\r', '').split('\n'):
        name = FIELDS.get(line[4:].strip()) if line.startswith('### ') else None
        if name and name not in found and now != 'note':
            now = name
            found[now] = ''
        elif now:
            found[now] += line + '\n'
    return {name: '' if text.strip() == '_No response_' else clean(text, 500 if name == 'note' else 100) for name, text in found.items()}


def number_only(text):
    """A version such as 27.3, or nothing."""
    found = re.fullmatch(r'(?:macOS |Homeport )?(\d{1,3}(?:\.\d{1,3}){0,3})', text, re.I)
    return found[1] if found else ''


def parse(issue):
    if not isinstance(issue, dict) or type(issue.get('number')) is not int:
        return None
    labels = {(l.get('name') if isinstance(l, dict) else l) for l in issue.get('labels') or []}
    if issue.get('pull_request') or issue.get('state_reason') == 'not_planned' or 'hidden' in labels:
        return None
    f = fields(issue.get('body') or '')
    rating = CODES.get(f.get('rating', '').lower().rstrip('.'))
    chip = re.search(r'\bM(\d{1,2})(?: (Pro|Max|Ultra))?\b', f.get('chip', ''), re.I | re.A)
    if not rating or not chip or not key(f.get('game', '')):
        return None
    exe, memory = f.get('exe', '').lower(), re.fullmatch(r'(\d{1,4}) ?GB', f.get('memory', ''), re.I | re.A)
    made = str(issue.get('created_at') or '')[:10]
    return {'number': issue['number'], 'person': (issue.get('user') or {}).get('id'), 'date': made if re.fullmatch(r'\d{4}-\d\d-\d\d', made, re.A) else '',
            'name': f['game'], 'key': key(f['game']), 'exe': exe[:16] if re.fullmatch(r'[0-9a-f]{16,64}', exe) else '', 'rating': rating,
            'chip': 'M' + str(int(chip[1])) + (' ' + chip[2].title() if chip[2] else ''), 'memory': memory[1] + ' GB' if memory else '',
            'macos': number_only(f.get('macos', '')), 'homeport': number_only(f.get('homeport', '')), 'note': f.get('note', '')}


def middle(reports):
    """The middle rating; between two, the worse one."""
    places = sorted(ORDER.index(r['rating']) for r in reports)
    return ORDER[places[len(places) // 2]]


def collect(issues, known=()):
    """The games, each with its reports, the newest last. A report belongs to the game with its program, or else its name."""
    games, by_exe, by_key = [], {}, {}

    def add(name, exe, tested=None):
        game = {'name': name, 'key': key(name), 'reports': [], 'tested': tested}
        games.append(game)
        by_key.setdefault(game['key'], game)
        if exe:
            by_exe[exe] = game
        return game

    for k in known:
        add(k['name'], k['exe'], k)
    newest = {}
    for r in sorted(filter(None, map(parse, issues)), key=lambda r: r['number']):
        game = by_exe.get(r['exe']) if r['exe'] else None
        game = game or by_key.get(r['key']) or add(r['name'], r['exe'])
        if r['exe']:
            by_exe.setdefault(r['exe'], game)
        newest[(r['person'], id(game), r['chip'])] = (game, r)
    for game, r in sorted(newest.values(), key=lambda pair: pair[1]['number']):
        game['reports'].append(r)
    return sorted((g for g in games if g['reports'] or g['tested']), key=lambda g: g['key'])


def mistake(k):
    """What is wrong with an entry of known.json, or None."""
    if not isinstance(k, dict):
        return 'is not an object'
    if extra := set(k) - {'name', 'exe', 'rating', 'note', 'tested'}:
        return f'has unknown fields: {", ".join(sorted(extra))}'
    if not isinstance(k.get('name'), str) or not key(k['name']) or clean(k['name'], 100) != k['name']:
        return 'needs a name'
    if not re.fullmatch(r'[0-9a-f]{16}', str(k.get('exe'))):
        return 'needs exe, the first 16 digits of the SHA-256 of its program'
    if k.get('rating') not in ORDER:
        return f'needs a rating: {", ".join(ORDER)}'
    note, tested = k.get('note', ''), k.get('tested')
    if not isinstance(note, str) or clean(note, 200) != note or '://' in note:
        return 'has a note that is not one line of up to 200 characters without links'
    if k['rating'] != 'well' and not note:
        return 'needs a note that names the problem'
    if not isinstance(tested, dict) or set(tested) != {'homeport', 'chip', 'macos', 'date'} or not all(isinstance(v, str) for v in tested.values()):
        return 'needs tested: homeport, chip, macos and date'
    if number_only(tested['homeport']) != tested['homeport'] or number_only(tested['macos']) != tested['macos'] or not re.fullmatch(r'M\d{1,2}( (Pro|Max|Ultra))?', tested['chip']):
        return 'has a wrong version or chip under tested'
    try:
        if not re.fullmatch(r'\d{4}-\d\d-\d\d', tested['date']) or date.fromisoformat(tested['date']) > datetime.now(timezone.utc).date():
            return 'has a test date in the future or not as YYYY-MM-DD'
    except ValueError:
        return 'has a test date that does not exist'
    return None


def load_known(path=KNOWN):
    with open(path, encoding='utf-8') as f:
        known = json.load(f)['known']
    seen = set()
    for n, k in enumerate(known, 1):
        wrong = mistake(k)
        for same in [] if wrong else (k['exe'], key(k['name'])):
            wrong = wrong or (f'is there twice ({same})' if same in seen else None)
            seen.add(same)
        if wrong:
            raise ValueError(f'known.json: entry {n} {wrong}')
    return known


def rating_of(game):
    return middle(game['reports']) if game['reports'] else game['tested']['rating']


def data(games):
    out = []
    for g in games:
        one = {'name': g['name'], 'rating': rating_of(g), 'reports': len(g['reports']), 'counts': {c: sum(r['rating'] == c for r in g['reports']) for c in ORDER},
               'exes': sorted({r['exe'] for r in g['reports'] if r['exe']} | ({g['tested']['exe']} if g['tested'] else set()))}
        if g['tested']:
            one['tested'] = {'rating': g['tested']['rating'], 'note': g['tested'].get('note', ''), **g['tested']['tested']}
        out.append(one)
    return {'version': 1, 'updated': datetime.now(timezone.utc).strftime('%Y-%m-%d'), 'games': out}


def many(count, word):
    return f'{count} {word}' + ('' if count == 1 else 's')


def main(source, folder):
    from page import page
    with open(source, encoding='utf-8') as f:
        issues = [json.loads(line) for line in f if line.strip()]
    games = collect(issues, load_known())
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, 'games.json'), 'w', encoding='utf-8') as f:
        json.dump(data(games), f, ensure_ascii=False, separators=(',', ':'))
    with open(os.path.join(folder, 'index.html'), 'w', encoding='utf-8') as f:
        f.write(page(games))
    print(f'{many(len(games), "game")}, {many(sum(len(g["reports"]) for g in games), "report")} counted of {many(len(issues), "issue")}, {sum(bool(g["tested"]) for g in games)} tested by us')


if __name__ == '__main__':
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(*sys.argv[1:])
