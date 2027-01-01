"""The reason why a game ended comes first in what the player reads."""
import os, sys, unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../app'))
import reasons


class Reasons(unittest.TestCase):
    def test_a_stop(self):
        said = 'SDL: noise\nconverted program stopped: it called NoSuchCall in KERNEL32 from 0x401000, which the bridge does not have yet\nlater noise\n'
        text = reasons.ended(70, said)
        self.assertTrue(text.startswith('It stopped: it called NoSuchCall in KERNEL32 from 0x401000, which the bridge does not have yet.\nexit 70: SDL: noise'), text)

    def test_the_games_own_message(self):
        said = 'message "Sorry": No joystick.\nPlug one in.\nconverted program ended with exit code 6\n'
        self.assertEqual(reasons.why_it_ended(6, said), 'It showed the message "Sorry: No joystick.\nPlug one in." and ended (exit code 6).')

    def test_what_nobody_read(self):
        said = 'x\nconverted program wrote this, where nobody reads it:\npanic: no picture\n\ngoroutine 1\nconverted program ended with exit code 2\n'
        self.assertEqual(reasons.why_it_ended(2, said), 'It ended by itself with exit code 2. Its last words: panic: no picture\n\ngoroutine 1')

    def test_it_asks_something_first(self):
        said = ('message "Old": x\nmessage "Welcome": Do you agree: yes or no?\nRead it.\nthis hidden run ends at that box, as nobody has read it; the buttons are Yes, No. '
                'To press one: --answer 0:Welcome=Yes\nno picture\n')
        self.assertEqual(reasons.asks_first(78, said), 'It says "Welcome: Do you agree: yes or no?\nRead it." and offers Yes, No.')
        self.assertIsNone(reasons.asks_first(1, said))
        self.assertIsNone(reasons.asks_first(78, 'the game ended with a code of its own\n'))

    def test_nothing_but_a_code(self):
        self.assertEqual(reasons.ended(3, ''), 'It ended by itself with exit code 3.\nexit 3')
        self.assertEqual(reasons.why_it_ended(0, ''), 'It ended by itself before its picture was taken.')
        self.assertIn('This copy seems to need Steam', reasons.why_it_ended(0, f'a\n{reasons.NO_STEAM}\nb'))
        with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../convert/shared/steam.h'), encoding='utf-8') as f:
            self.assertIn(reasons.NO_STEAM, f.read())
        self.assertEqual(reasons.why_it_ended(3, reasons.NO_STEAM), 'It ended by itself with exit code 3.')
        self.assertEqual(reasons.why_it_ended(-11, ''), 'The Mac ended it (signal 11).')


if __name__ == '__main__':
    unittest.main()
