"""The hidden run that Homeport takes a new game's picture in reaches nobody: the player has not agreed to anything yet."""
import os, sys, tempfile, unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../app'))
import trial


class Trial(unittest.TestCase):
    def test_the_network_is_off_before_the_game_starts(self):
        seen = {}

        def capture(command, environment, wait):
            with open(os.path.join(environment['HOME'], 'Library/Application Support/little/kit-settings.txt'), encoding='utf-8') as f:
                seen['settings'] = f.read()
            seen['home'] = environment['HOME']
            return 1, '', True

        class Problem(Exception):
            def __init__(self, text, detail=''):
                super().__init__(text)
                self.detail = detail

        recipe = {'id': 'little', 'title': 'Little', 'picture': {'at': 100}}
        with tempfile.TemporaryDirectory() as work, self.assertRaises(Problem):
            trial.try_out(recipe, 'runner', work, capture, None, None, Problem, None)
        self.assertEqual(seen['settings'], 'network\t0\n')
        self.assertFalse(os.path.exists(seen['home']))


if __name__ == '__main__':
    unittest.main()
