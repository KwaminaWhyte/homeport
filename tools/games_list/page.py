"""The page of the games list: one file that needs nothing else, for light and dark, large and small screens.

Whatever people wrote goes through text(), which escapes it. Besides that, the page allows only its own script and style, by
their hashes, so that even a mistake here could not make a stranger's text run."""
import base64, hashlib, html

from build import ORDER, REPO, WORDS, many, rating_of

SIGNS = {'well': '\u2713', 'problems': '~', 'starts': '!', 'no': '\u00d7'}     # never by color alone

STYLE = """
:root { color-scheme: light dark; --back: light-dark(#fbf5e9, #130b11); --card: light-dark(#fffdf8, #21151f); --ink: light-dark(#2a1522, #fdf5e3); --quiet: light-dark(#6d5a66, #c0b0b8);
  --edge: light-dark(#e3d8c8, #40303c); --well: light-dark(#17672c, #6fdc8b); --problems: light-dark(#7a5200, #f3bf5a); --starts: light-dark(#9c4100, #ff9e64); --no: light-dark(#b0232a, #ff8a86); }
* { box-sizing: border-box; }
[hidden] { display: none !important; }
body { margin: 0 auto; max-width: 800px; padding: 40px 18px 60px; background: var(--back); color: var(--ink); font: 16px/1.5 -apple-system, system-ui, sans-serif; }
h1, h2, button, .rating { font-family: ui-rounded, -apple-system, system-ui, sans-serif; }
h1 { font-size: 34px; line-height: 1.15; margin: 0 0 10px; }
p { margin: 0 0 12px; max-width: 65ch; }
small, .quiet { color: var(--quiet); font-size: 14px; }
form { position: sticky; top: 0; z-index: 1; background: var(--back); padding: 12px 0; }
input { width: 100%; height: 46px; padding: 0 16px; border: 1px solid var(--edge); border-radius: 23px; background: var(--card); color: inherit; font: inherit; }
.grades { display: flex; flex-wrap: wrap; gap: 8px; margin-top: 10px; }
button { min-height: 44px; padding: 0 15px; border: 1px solid var(--edge); border-radius: 22px; background: var(--card); color: inherit; font-size: 14px; font-weight: 600; cursor: pointer; }
button[aria-pressed=true] { background: var(--ink); border-color: var(--ink); color: var(--back); }
:focus-visible { outline: 3px solid light-dark(#8a3fd1, #c79bff); outline-offset: 2px; }
details { margin-top: 10px; border: 1px solid var(--edge); border-radius: 16px; background: var(--card); }
summary { display: grid; grid-template-columns: 1fr auto 9px; gap: 2px 14px; align-items: center; padding: 13px 16px; border-radius: 16px; cursor: pointer; list-style: none; }
summary::-webkit-details-marker { display: none; }
summary::after { content: ''; grid-area: 1 / 3 / 3 / 4; width: 8px; height: 8px; margin-top: -4px; border: solid var(--quiet); border-width: 0 2px 2px 0; transform: rotate(45deg); }
details[open] > summary::after { margin-top: 4px; transform: rotate(225deg); }
h2 { margin: 0; font-size: 18px; line-height: 1.3; overflow-wrap: anywhere; }
summary small { grid-column: 1; }
.rating { font-size: 14px; font-weight: 700; }
summary .rating { grid-area: 1 / 2 / 3 / 3; text-align: right; }
.sign { display: inline-block; margin-right: 5px; }
.well { color: var(--well); } .problems { color: var(--problems); } .starts { color: var(--starts); } .no { color: var(--no); }
.more { padding: 0 16px 6px; }
.more > * { margin: 0; padding: 11px 0; border-top: 1px solid var(--edge); }
.more p { max-width: none; overflow-wrap: anywhere; }
.more div > p { margin: 3px 0 0; }
a { color: inherit; display: inline-block; padding: 6px 0; }
@media (max-width: 520px) { body { padding-top: 26px; } form { position: static; } h1 { font-size: 28px; } summary { grid-template-columns: 1fr 9px; } summary::after { grid-area: 1 / 2 / 4 / 3; } summary .rating { grid-area: 3 / 1; text-align: left; } button { padding: 0 12px; } }
"""

SCRIPT = """
const words = document.querySelector('input'), grades = [...document.querySelectorAll('button')], games = [...document.querySelectorAll('details')], said = document.querySelector('[role=status]');
const plain = text => text.normalize('NFKD').toLowerCase().replace(/[^\\p{L}\\p{N}]/gu, '');
const names = games.map(game => plain(game.querySelector('h2').textContent));
let grade = '';
function show() {
  const wanted = plain(words.value);
  let left = 0;
  games.forEach((game, i) => { game.hidden = !names[i].includes(wanted) || (grade && game.dataset.rating !== grade); left += !game.hidden; });
  said.textContent = left === games.length ? '' : left ? left + (left === 1 ? ' game' : ' games') + ' shown' : 'No game like that in the list yet.';
}
words.oninput = show;
grades.forEach(button => button.onclick = () => { grade = button.value; grades.forEach(b => b.setAttribute('aria-pressed', b === button)); show(); });
document.querySelector('form').onsubmit = event => event.preventDefault();
document.querySelector('form').hidden = false;
"""


def text(words):
    return html.escape(str(words), quote=True)


def hashed(source):
    return "'sha256-" + base64.b64encode(hashlib.sha256(source.encode()).digest()).decode() + "'"


def rating(code):
    return f'<span class="rating {code}"><span class="sign" aria-hidden="true">{SIGNS[code]}</span>{WORDS[code]}</span>'


def mac(chip, memory, macos, homeport):
    return text(', '.join(part for part in (chip, memory, macos and 'macOS ' + macos, homeport and 'Homeport ' + homeport) if part))


def report(r):
    note = f'<p>{text(r["note"])}</p>' if r['note'] else ''
    number = int(r['number'])
    when = f', {text(r["date"])}' if r['date'] else ''
    return f'<div>{rating(r["rating"])}<br><small>{mac(r["chip"], r["memory"], r["macos"], r["homeport"])}{when}</small>{note}<div><small><a href="{REPO}/issues/{number}">Report {number}</a></small></div></div>'


def game(g):
    reports, tested = g['reports'], g['tested']
    count = ', '.join(part for part in (many(len(reports), 'report') if reports else '', 'tested by us' if tested else '') if part)
    more = ''
    if len(reports) > 1:
        more += '<p class="quiet">' + ', '.join(f'{n} \u00d7 {WORDS[code]}' for code in ORDER if (n := sum(r['rating'] == code for r in reports))) + '</p>'
    if tested:
        t, note = tested['tested'], f'<p>{text(tested["note"])}</p>' if tested.get('note') else ''
        more += f'<div>{rating(tested["rating"])}<br><small>Tested by us: {mac(t["chip"], "", t["macos"], t["homeport"])}, {text(t["date"])}</small>{note}</div>'
    more += ''.join(report(r) for r in reversed(reports))
    code = rating_of(g)
    return (f'<details data-rating="{code}"><summary><h2>{text(g["name"])}</h2><small>{count[:1].upper() + count[1:]}</small>{rating(code)}</summary>'
            f'<div class="more">{more}</div></details>')


def page(games):
    reports = [r for g in games for r in g['reports']]
    people, tested = len({r['person'] for r in reports}), sum(bool(g['tested']) for g in games)
    numbers = f'{many(len(games), "game")}. {many(len(reports), "report")} from {people} {"person" if people == 1 else "people"}. {tested} tested by us.'
    buttons = f'<button type="button" value="" aria-pressed="true">All {len(games)}</button>' + ''.join(
        f'<button type="button" value="{code}" aria-pressed="false">{WORDS[code]} {n}</button>' for code in ORDER if (n := sum(rating_of(g) == code for g in games)))
    return f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src {hashed(STYLE)}; script-src {hashed(SCRIPT)}; base-uri 'none'; form-action 'none'">
<meta name="referrer" content="no-referrer">
<title>How games run in Homeport</title>
<style>{STYLE}</style>
</head>
<body>
<header>
<h1>How games run in Homeport</h1>
<p>Homeport makes Mac apps from old Windows games that people own. This is what they said about how their games run.</p>
<p class="quiet">{numbers} A game shows the middle rating of its reports; between two, the worse one. With only one or two reports, take it as a hint.</p>
<p class="quiet">To add yours, open a game in Homeport and choose \u201cHow does it run?\u201d</p>
</header>
<form role="search" hidden>
<input type="search" placeholder="Find a game" aria-label="Find a game" autocomplete="off">
<div class="grades" role="group" aria-label="Show">{buttons}</div>
</form>
<p class="quiet" role="status"></p>
<main>
{chr(10).join(map(game, games)) or '<p>No reports yet.</p>'}
</main>
<script>{SCRIPT}</script>
</body>
</html>
"""
