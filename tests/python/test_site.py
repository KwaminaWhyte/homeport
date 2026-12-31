#!/usr/bin/env python3
"""The website says what is so: every game of the list, the newest release, and no picture or place that is not there."""
import glob, html, json, os, re, sys, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'site'))
import fill

WORDS = ('no', 'one', 'two', 'three', 'four', 'five', 'six', 'seven', 'eight', 'nine', 'ten', 'eleven', 'twelve', 'thirteen', 'fourteen', 'fifteen', 'sixteen')


def release(tag, name='Homeport-1.zip', date='2026-12-29T20:22:55Z', draft=False):
    return {'tag_name': tag, 'draft': draft, 'published_at': date, 'assets': [{'name': 'farc-1.tar.gz', 'size': 5, 'browser_download_url': 'no'},
                                                                             {'name': name, 'size': 88_045_785, 'browser_download_url': f'https://example.org/{tag}'}]}


class Site(unittest.TestCase):
    def setUp(self):
        with open(os.path.join(ROOT, 'site/index.html'), encoding='utf-8') as f: self.page = f.read()
        self.games = []
        for file in glob.glob(os.path.join(ROOT, 'app/games/*.json')):
            with open(file, encoding='utf-8') as f: self.games.append(json.load(f))

    def test_every_game_of_the_list(self):
        titles = [html.unescape(t) for t in re.findall(r'<figcaption><h3>(.*?)</h3>', self.page)]
        for game in self.games: self.assertTrue(any(game['title'].startswith(t.replace(' 16.0', '')) for t in titles), game['title'])
        self.assertEqual(len(titles), len(self.games))
        self.assertIn(f'{WORDS[len(self.games)].capitalize()} games are on its list', self.page)

    def test_which_ones_it_downloads(self):
        one = self.page.split('One click, and Homeport downloads them')[1].split('Bring your own copy')[0]
        self.assertEqual(sorted(re.findall(r'<h3>(.*?)</h3>', one)), sorted(g['title'] for g in self.games if 'download' in g))

    def test_pictures_and_places_are_there(self):
        for file in re.findall(r'(?:src|poster)="([^"]+)"', self.page): self.assertTrue(os.path.exists(os.path.join(ROOT, 'site', file)), file)
        for place in re.findall(r'href="#([^"]+)"', self.page): self.assertIn(f'id="{place}"', self.page)
        for image in re.findall(r'<img[^>]*>', self.page): self.assertRegex(image, r'\balt="')
        self.assertEqual(self.page.count('<button'), len(re.findall(r'<img', self.page.split('class="port"')[1].split('</header>')[0])))

    def test_the_newest_release(self):
        found = fill.newest([release('v0.1.1-preview.2'), release('v0.1.10', date='2027-01-02T00:00:00Z'), release('v0.1.9'), release('v0.2.0', draft=True), release('v0.3.0', 'Notes.zip')])
        self.assertEqual(found, {'version': '0.1.10', 'date': '2 January 2027', 'size': '88', 'download': 'https://example.org/v0.1.10'})
        filled = fill.fill(self.page, found)
        self.assertNotIn('{{', filled)
        self.assertIn('href="https://example.org/v0.1.10"', filled)
        with self.assertRaises(ValueError): fill.newest([release('v0.3.0', 'Notes.zip')])
        with self.assertRaises(ValueError): fill.fill(self.page + '{{more}}', found)


if __name__ == '__main__': unittest.main()
