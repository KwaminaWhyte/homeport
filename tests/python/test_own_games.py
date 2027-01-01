#!/usr/bin/env python3
"""app/own_games.py: a game that has no recipe is recognised, named and described by what is in its folder."""
import hashlib, json, os, sys, tempfile, unittest
from unittest import mock

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path[:0] = [os.path.join(ROOT, 'app')]
import check_game, make_game, own_games, unity


def digest(path):
    with open(path, 'rb') as f:
        return hashlib.sha256(f.read()).hexdigest()


class OwnGames(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base, self.said, self.refused = os.path.realpath(temp.name), {}, set()
        patch = mock.patch.object(own_games, 'facts', side_effect=lambda exe: self.said.get(os.path.basename(exe), {}))
        patch.start()
        self.addCleanup(patch.stop)

    def put(self, name, size=100):
        path = os.path.join(self.base, name)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write((b'MZ' + name.encode() * size)[:size])
        return path

    def find(self, place, known=(), wanted=None, name='', **more):
        place = os.path.join(self.base, place)
        recipe, root, exe = own_games.find(place, wanted, name, list(known), make_game.ranked_programs(place), digest,
                                           lambda path: os.path.basename(path) in self.refused, make_game.Problem, **more)
        self.assertEqual(make_game.validate_recipe(recipe), [])
        return recipe, os.path.relpath(root, self.base), os.path.relpath(exe, self.base)

    def listed(self, **more):
        return {'id': 'demo', 'title': 'The Demo', 'maker': 'M', 'year': 2001, 'about': 'a', 'known': 'Played to its end.', 'keys': [['X', 'Jump']], 'starts': ['0x401000'],
                'program': {'path': 'Demo.exe', 'sha256': '0' * 64, 'version': '1.0'}, 'files': ['data/*'], **more}

    def test_a_game_says_what_it_is(self):
        self.put('Salt/Salt Harbour.exe'), self.put('Salt/Salt Harbour_Data/level0'), self.put('Salt/UnityCrashHandler64.exe', 9000)
        with open(os.path.join(self.base, 'Salt/Salt Harbour_Data/app.info'), 'w') as f:
            f.write('Some Studio\nSalt Harbour')
        self.said['Salt Harbour.exe'] = {'legalcopyright': '(c) 2019 Unity 2022', 'fileversion': '2022.3.62'}
        recipe, root, exe = self.find('Salt')
        self.assertEqual((root, exe), ('Salt', 'Salt/Salt Harbour.exe'))
        self.assertEqual([recipe[k] for k in ('id', 'title', 'maker', 'year', 'files', 'own')], ['win-salt-harbour', 'Salt Harbour', 'Some Studio', 2022, ['**'], True])
        self.assertNotIn('start_in', recipe)

    def test_a_product_that_is_the_engine(self):
        for folder, stem, product, want in (('Track Racer', 'TrackRacer', 'OtherPlanet', 'Track Racer'), ('Track Racer v1.2', 'TrackRacer', 'OtherPlanet', 'Track Racer'),
                                            ('Track Racer', 'TrackRacer', 'Track Racer: Gold', 'Track Racer: Gold'), ('Downloads', 'TrackRacer', 'Night Drive', 'Night Drive'),
                                            ('sdr2', 'sdr2', 'Night Drive', 'Night Drive'), ('Track Racer', 'TrackRacer', '', 'Track Racer')):
            self.said[stem + '.exe'] = {'productname': product}
            self.assertEqual(own_games.named(self.put(f'{folder}/{stem}.exe'))[0], want, (folder, stem, product))

    def test_names(self):
        for given, want in (('hollow_knight', 'Hollow Knight'), ('HollowKnight-Win64-Shipping', 'Hollow Knight'), ('ski32', 'Ski32'), ('Game_x64', 'Game')):
            self.assertEqual(own_games.from_name(given), want)
        self.assertEqual(own_games.clean(' Half/Life™\n 2 (TM) '), 'Half Life 2')
        self.assertEqual(own_games.id_of('Baldur\'s Gate: Dark Alliance'), 'win-baldurs-gate-dark-alliance')
        japanese = own_games.id_of('ゆめにっき')
        self.assertRegex(japanese, r'^win-[0-9a-f]{10}$')
        self.assertNotEqual(japanese, own_games.id_of('洞窟物語'))
        # What an engine says is no title: then the program's name is, and then that of the copy.
        self.said['Fun_Game2.exe'] = {'productname': 'Unity Player', 'companyname': 'DefaultCompany'}
        self.assertEqual(own_games.named(self.put('a/Fun_Game2.exe')), ('Fun Game2', 'Unknown maker'))
        self.assertEqual(own_games.named(self.put('a/game.exe'), 'Deep_Sea.zip'), ('Deep Sea', 'Unknown maker'))

    def test_the_year_is_only_told_when_it_is_known(self):
        exe = self.put('a/b.exe')
        self.assertIsNone(own_games.year_of(exe))
        self.assertNotIn('year', self.find('a')[0])
        self.said['b.exe'] = {'legalcopyright': 'Copyright 1998-2003, 12003 and 2999'}
        self.assertEqual(own_games.year_of(exe), 2003)

    def test_the_folder_of_a_game(self):
        for exe, place, want, start in (('A/A/Binaries/Win64/A-Win64-Shipping.exe', 'A', 'A', 'A/Binaries/Win64'), ('B/bin/b.exe', 'B', 'B', 'bin'), ('C/in/here/c.exe', 'C', 'C/in/here', None),
                                        ('D/bin/d.exe', 'D/bin', 'D/bin', None), ('E/System/e.exe', 'E/System/e.exe', 'E', 'System')):
            self.put(exe), self.put('A/Engine/x')
            recipe, root, _ = self.find(place)
            self.assertEqual((root, recipe.get('start_in')), (want, start), exe)

    def test_a_program_from_downloads_comes_alone(self):
        self.put('Downloads/tetris.exe'), self.put('Downloads/taxes.pdf')
        with mock.patch.dict(os.environ, HOME=self.base):
            self.assertEqual(self.find('Downloads/tetris.exe')[0]['files'], [])
            self.put('Downloads/bin/pong.exe')
            self.assertEqual(self.find('Downloads/bin/pong.exe')[1], 'Downloads/bin')

    def test_which_program_is_the_game(self):
        for name, size in (('unins000.exe', 9000), ('vcredist_x86.exe', 9000), ('Setup.exe', 9000), ('Start Demo.exe', 50), ('Demo Main.exe', 500)):
            self.put('a/' + name, size)
        self.assertEqual(self.find('a')[2], 'a/Demo Main.exe')
        self.put('b/Small.exe', 50), self.put('b/game/Large.exe', 5000), self.put('b/game/tool/Tiny.exe', 10)
        self.assertEqual(self.find('b')[2], 'b/Small.exe')
        self.refused = {'Small.exe'}        # it only starts the other, in .NET
        self.assertEqual(self.find('b')[2], 'b/game/Large.exe')
        self.refused = {'Small.exe', 'Large.exe'}       # then the reason that is told is the first one's
        self.assertEqual(self.find('b')[2], 'b/Small.exe')

    def test_of_two_alike_the_one_that_the_copy_is_called_after(self):
        self.put('Town/Bonus_Town.exe', 500), self.put('Town/FogTown3.exe', 500), self.put('Town/Setup.exe', 900)
        self.assertEqual(self.find('Town')[2], 'Town/Bonus_Town.exe')     # nothing tells
        self.assertEqual(self.find('Town', name='_shop.com_Fog_Town3.zip')[2], 'Town/FogTown3.exe')
        self.put('Town/Large.exe', 5000)
        self.assertEqual(self.find('Town', name='FogTown3.zip')[2], 'Town/Large.exe')     # only among equals

    def test_what_is_no_game(self):
        self.put('a/Setup.exe'), self.put('b/Step 1 - Disable Defender.exe'), self.put('c/_Redist/dxsetup.exe'), self.put('d/readme.txt')
        for place in 'abcd':
            self.assertRaises(make_game.Problem, self.find, place)
        self.put('e/Demo.exe')
        self.assertRaises(make_game.Problem, self.find, 'e', strict=True)       # beside layers that are still to be opened
        self.assertEqual(self.find('e', [self.listed(program={**self.listed()['program'], 'sha256': digest(self.put('e/Demo.exe'))})], strict=True)[0]['known'], 'Played to its end.')

    def test_another_version_of_a_game_with_a_recipe(self):
        self.put('a/Demo.exe')
        for wanted in (None, 'demo'):
            recipe, _, _ = self.find('a', [self.listed()], wanted)
            self.assertEqual([recipe[k] for k in ('id', 'title', 'year', 'keys', 'files')], ['demo', 'The Demo', 2001, [['X', 'Jump']], ['**']])
            self.assertNotIn('starts', recipe)
            self.assertIn('another version', recipe['known'])
            self.assertEqual(recipe['program']['sha256'], digest(os.path.join(self.base, 'a/Demo.exe')))
        self.said['other.exe'] = {'productname': 'THE DEMO™'}      # it has another name and calls itself the same
        self.put('b/other.exe')
        self.assertEqual(self.find('b', [self.listed()])[0]['id'], 'demo')
        # A name that says nothing does not make two games one, unless the player says so.
        any_game = self.listed(program={'path': 'game.exe', 'sha256': '0' * 64, 'version': '1'})
        self.put('Other/game.exe')
        self.assertEqual(self.find('Other', [any_game], name='Other')[0]['id'], 'win-other')
        self.assertEqual(self.find('Other', [any_game], 'demo')[0]['id'], 'demo')
        with self.assertRaises(make_game.Problem) as caught:
            self.find('b', [self.listed(title='Something Else')], 'demo')
        self.assertEqual(str(caught.exception), 'This is not Something Else.')

    def test_its_recipe_is_kept_and_found_again(self):
        self.put('a/Demo Main.exe')
        recipe, _, _ = self.find('a')
        support = os.path.join(self.base, 'support')
        own_games.keep(recipe, support)
        own_games.keep({**self.listed(), 'own': True}, support)     # has its place on the list
        own_games.keep(recipe, None)
        kept, problems = make_game.load_recipes(own_games.folder(support))
        self.assertEqual((kept, problems), ([recipe], []))
        self.assertEqual(self.find('a', kept), (recipe, 'a', 'a/Demo Main.exe'))
        with open(os.path.join(self.base, 'a/Demo Main.exe'), 'ab') as f:      # an update of the game keeps its place and its saves
            f.write(b'more')
        newer = self.find('a', kept, recipe['id'])[0]
        self.assertEqual((newer['id'], newer['known']), (recipe['id'], recipe['known']))
        self.assertNotEqual(newer['program'], recipe['program'])

    def test_what_the_trial_showed_is_told(self):
        self.put('a/Demo.exe')
        recipe = self.find('a')[0]
        good, bad = own_games.told(recipe, True), own_games.told(recipe, False, 'It ended with 1.')
        self.assertEqual((make_game.validate_recipe(good), make_game.validate_recipe(bad)), ([], []))
        self.assertIn('showed this picture', good['known'])
        self.assertIn('It ended with 1.', bad['known'])
        long = own_games.told(recipe, False, 'Demo was built but did not start properly. It stopped: no such call.\nexit 3: a log\nmore of it')
        self.assertIn('as far as a picture. It stopped: no such call. How far', long['known'])

    def test_no_recipe_of_ours_is_marked_as_the_player_s(self):
        valid, problems = make_game.load_recipes(os.path.join(ROOT, 'app/games'))
        self.assertEqual(problems, [])
        self.assertFalse([r['id'] for r in valid if r.get('own') or r['id'].startswith(own_games.PREFIX)])


if __name__ == '__main__':
    unittest.main()
