"""The public list of how games run: what counts, what is left out, and that a stranger's text stays text.

Based on compat/tests/test_build.py of https://github.com/nivogli/nivovk, changed for Homeport.
Copyright 2026 Sercan Firat, Nivogli. Apache-2.0, see tools/games_list/LICENSE-APACHE."""
import html.parser, json, os, re, subprocess, sys, tempfile, unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
FOLDER = os.path.join(ROOT, 'tools', 'games_list')
sys.path.insert(0, FOLDER)
import build
import page

EXE = '0123456789abcdef'


def issue(n, game='Über Quest', rating='Runs well', chip='Apple M5 Pro', exe=EXE, person=None, note='x', **other):
    body = (f'### Game\n\n{game}\n\n### Rating\n\n{rating}\n\n### Program\n\n{exe or "_No response_"}\n\n### Chip\n\n{chip}\n\n### Memory\n\n24 GB\n\n'
            f'### macOS\n\n27.3\n\n### Homeport\n\n0.1\n\n### Note\n\n{note}\n')
    return {'number': n, 'body': body, 'user': {'id': person or n}, 'created_at': '2026-12-20T10:00:00Z', 'labels': [], **other}


def known(**other):
    k = {'name': 'Über Quest', 'exe': EXE, 'rating': 'well', 'tested': {'homeport': '0.1', 'chip': 'M4 Pro', 'macos': '27.3', 'date': '2026-12-20'}} | other
    return {name: value for name, value in k.items() if value is not None}


class Tags(html.parser.HTMLParser):
    """What a browser would make of the page."""
    def __init__(self, source):
        super().__init__()
        self.tags, self.links, self.attributes, self.words = [], [], set(), ''
        self.feed(source)

    def handle_starttag(self, tag, attributes):
        self.tags.append(tag)
        self.attributes |= {name for name, _ in attributes}
        self.links += [value for name, value in attributes if name in ('href', 'src')]

    def handle_data(self, data):
        self.words += data


class Reports(unittest.TestCase):
    def test_games_are_told_apart_by_program_then_name(self):
        games = build.collect([issue(1), issue(2, game='uber quest II', rating='does not start'), issue(3, game='UBER quest!', exe=''), issue(4, game='Other', exe='f' * 16),
                               issue(5, game='Über Quest', exe='e' * 64)])
        self.assertEqual([(g['name'], [r['number'] for r in g['reports']]) for g in games], [('Other', [4]), ('Über Quest', [1, 2, 3, 5])])

    def test_one_person_counts_once_for_a_game_and_chip_with_the_newest(self):
        games = build.collect([issue(5, person=9, rating='Does not start'), issue(1, person=9), issue(3, person=9, game='Another spelling')])
        self.assertEqual([r['number'] for r in games[0]['reports']], [5])
        self.assertEqual(len(build.collect([issue(1, person=9), issue(2, person=9, chip='M4')])[0]['reports']), 2)
        self.assertEqual(len(build.collect([issue(1, person=9), issue(2, person=9, game='Other', exe='')])), 2)

    def test_the_middle_rating_is_the_worse_of_two(self):
        def of(*ratings):
            return build.middle([{'rating': r} for r in ratings])
        self.assertEqual([of('well', 'problems'), of('no', 'well', 'well'), of('no', 'starts', 'well')], ['problems', 'well', 'starts'])

    def test_left_out(self):
        self.assertEqual(build.collect([issue(1, rating='great'), issue(2, chip='Intel'), issue(3, state_reason='not_planned'), issue(4, labels=[{'name': 'hidden'}]), issue(5, labels=['hidden']),
                                        issue(6, pull_request={'url': 'x'}), issue(7, game='!!'), {'number': 8, 'body': None}, {'number': '9'}, {}, [], None,
                                        {'number': 10, 'body': 'Homeport crashed', 'user': None}]), [])
        self.assertEqual(len(build.collect([issue(1, state_reason='completed'), issue(2, user=None)])[0]['reports']), 2)

    def test_a_heading_in_the_note_changes_nothing(self):
        for note in ('### Rating\n\nDoes not start', '### Game\n\nOther', '### Note\n\nagain'):
            report = build.collect([issue(1, note=note)])[0]['reports'][0]
            self.assertEqual((report['rating'], report['name']), ('well', 'Über Quest'))
        body = issue(1)['body'].replace('### Memory\n\n24 GB\n\n', '') + '### Memory\n\n8 GB\n'
        self.assertEqual(build.collect([issue(1) | {'body': body}])[0]['reports'][0]['memory'], '')

    def test_fields_hold_only_what_they_are_for(self):
        body = issue(1)['body'].replace('24 GB', 'lots').replace('27.3', '27.3"><b>').replace('0.1', 'javascript:1')
        report = build.collect([issue(1, exe='../../etc') | {'body': body.replace(EXE, '../../etc'), 'created_at': '<script>'}])[0]['reports'][0]
        self.assertEqual([report[k] for k in ('memory', 'macos', 'homeport', 'exe', 'date')], [''] * 5)


class Text(unittest.TestCase):
    NASTY = ['<script>alert(1)</script>', '"><img src=x onerror=alert(1)>', "' onmouseover='alert(1)", '</details></main><h1>Mine</h1>', '</script><script>alert(1)</script>', '&lt;script&gt;',
             '[click](javascript:alert(1))', 'https://example.com/copies', '<a href="https://example.com">x</a>', '{{7*7}} ${1}', '<!--', '<style>*{display:none}</style>']

    def test_what_strangers_write_is_only_text(self):
        plain = Tags(page.page(build.collect([issue(1)])))
        for words in self.NASTY:
            with self.subTest(words):
                source = page.page(build.collect([issue(1, game='Quest ' + words, note=words)]))
                found = Tags(source)
                self.assertEqual((found.tags, found.links, found.attributes), (plain.tags, plain.links, plain.attributes))
                self.assertEqual(found.links, [build.REPO + '/issues/1'])
                self.assertIn(' '.join(words.split()), found.words)

    def test_only_its_own_script_and_style_may_run(self):
        source = page.page([])
        rules = re.search(r'Content-Security-Policy" content="([^"]+)"', source)[1]
        self.assertNotIn('unsafe', rules)
        self.assertIn("default-src 'none'", rules)
        for tag in ('script', 'style'):
            inside = re.search(rf'<{tag}>(.*?)</{tag}>', source, re.S)[1]
            self.assertIn(page.hashed(inside), rules)
        self.assertNotIn(' style=', source)

    def test_nothing_invisible_and_nothing_endless(self):
        self.assertEqual(build.clean('a\u202eb\u200bc\x00\n d\u2028e', 100), 'abc d e')
        self.assertEqual(build.clean('e' + '\u0301\u0302\u0303\u0304\u0305' * 50, 100), 'é\u0302\u0303')
        self.assertEqual(len(build.clean('x' * 9999, 100)), 100)
        self.assertLessEqual(len(build.collect([issue(1, note='y' * 200000)])[0]['reports'][0]['note']), 500)


class Page(unittest.TestCase):
    def test_honest_counts(self):
        games = build.collect([issue(1), issue(2, rating='Does not start'), issue(3, person=1, game='Other', exe='')], [known(name='Alone', exe='a' * 16)])
        words = Tags(page.page(games)).words
        self.assertIn('3 games. 3 reports from 2 people. 1 tested by us.', words)
        self.assertIn('1 × Runs well, 1 × Does not start', words)
        self.assertIn('2 reports', words)
        self.assertIn('All 3', words)

    def test_ours_and_theirs_are_kept_apart(self):
        games = build.collect([issue(1, game='uber quest', rating='Does not start')], [known(note='Only the <b>start</b>.')])
        self.assertEqual((len(games), games[0]['name'], build.rating_of(games[0])), (1, 'Über Quest', 'no'))
        source = page.page(games)
        self.assertIn('1 report, tested by us', source)
        self.assertIn('Only the &lt;b&gt;start&lt;/b&gt;.', source)

    def test_nothing_yet(self):
        self.assertIn('No reports yet.', page.page([]))


class Known(unittest.TestCase):
    def load(self, *entries):
        with tempfile.NamedTemporaryFile('w', suffix='.json', encoding='utf-8') as f:
            json.dump({'known': entries}, f)
            f.flush()
            return build.load_known(f.name)

    def test_the_file_here_holds_only_the_free_games(self):
        self.assertEqual({k['name'] for k in build.load_known()}, {'Cave Story', 'Murk', 'SkiFree'})
        recipes = os.path.join(ROOT, 'app', 'games')
        for k in build.load_known():
            with open(os.path.join(recipes, build.key(k['name']) + '.json'), encoding='utf-8') as f:
                self.assertTrue(json.load(f)['program']['sha256'].startswith(k['exe']))

    def test_mistakes_stop_the_build(self):
        t = known()['tested']
        for bad in (dict(name='!!'), dict(name=None), dict(exe=None), dict(exe='12'), dict(exe='G' * 16), dict(rating='great'), dict(rating='problems'), dict(note='x' * 201), dict(note='see https://x.y'),
                    dict(note=1), dict(tested=None), dict(tested=t | {'date': '2999-01-01'}), dict(tested=t | {'date': '2026-02-30'}), dict(tested=t | {'chip': 'Intel'}), dict(tested=t | {'macos': 'new'}), dict(typo=1)):
            with self.subTest(bad), self.assertRaisesRegex(ValueError, 'entry 1'):
                self.load(known(**bad))
        for twice in (known(name='Other'), known(exe='a' * 16)):
            with self.assertRaisesRegex(ValueError, 'twice'):
                self.load(known(), twice)


class Whole(unittest.TestCase):
    def test_from_lines_to_files(self):
        with tempfile.TemporaryDirectory() as work:
            lines = os.path.join(work, 'issues.jsonl')
            with open(lines, 'w', encoding='utf-8') as f:
                f.write('\n'.join(json.dumps(i) for i in (issue(1), issue(2, note='</script>'), {'number': 3, 'body': 'a bug'})) + '\n\n')
            run = subprocess.run([sys.executable, '-B', os.path.join(FOLDER, 'build.py'), lines, os.path.join(work, 'site')], capture_output=True, text=True)
            self.assertEqual((run.returncode, run.stdout), (0, '4 games, 2 reports counted of 3 issues, 3 tested by us\n'), run.stderr)
            self.assertEqual(sorted(os.listdir(os.path.join(work, 'site'))), ['games.json', 'index.html'])
            with open(os.path.join(work, 'site', 'games.json'), encoding='utf-8') as f:
                games = {g['name']: g for g in json.load(f)['games']}
            self.assertEqual((games['Über Quest']['reports'], games['Über Quest']['counts']['well'], games['Über Quest']['exes']), (2, 2, [EXE]))
            self.assertEqual((games['SkiFree']['reports'], games['SkiFree']['tested']['rating']), (0, 'well'))

    def test_the_form_has_what_is_read_here(self):
        with open(os.path.join(ROOT, '.github', 'ISSUE_TEMPLATE', 'how-it-runs.yml'), encoding='utf-8') as f:
            form = f.read()
        self.assertEqual(re.findall(r'^    id: (\w+)$', form, re.M), list(build.FIELDS.values()))
        self.assertEqual(re.findall(r'\{label: (\w+)', form), list(build.FIELDS))
        for words in build.WORDS.values():
            self.assertIn(words, form)


if __name__ == '__main__':
    unittest.main()
