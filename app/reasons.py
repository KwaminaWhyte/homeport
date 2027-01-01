"""What the tools and the game itself said about why something did not work, in words for the player.

The kit writes these lines (convert/shared/last_words.c, kit/src/window/message_box.c), whatever the game did with its own output."""
import os, re

STOPPED = re.compile(r'^converted program stopped: (.+)$', re.M)
MESSAGE = re.compile(r'^message "(.*?)": (.*(?:\n(?!converted program |message "|\w+: ).+)*)', re.M)
LOST = re.compile(r'^converted program wrote this, where nobody reads it:\n(.*?)^converted program ended', re.M | re.S)
BOX_END = 'this hidden run ends at that box'
BUTTONS = re.compile(re.escape(BOX_END) + r'.*?; the buttons are (.*?)\. To press one: ', re.S)
NOBODY_ANSWERED = 78
NO_STEAM = 'the kit has no Steam client: the program asked for one'     # convert/bridge64/bridge64_mono.cpp
LONGEST = 600       # of a game's own text


def asks_first(code, output):
    """What a game asked before anything else, with the buttons of its box, or None. It may be an agreement, so nobody answers it for the
    player: the kit ends the trial there."""
    before, end, _ = output.rpartition(BOX_END)
    at = before.rfind('message "')
    if code != NOBODY_ANSWERED or not end or at < 0:
        return None
    title, _, text = before[at + len('message "'):].partition('": ')
    buttons = BUTTONS.findall(output)
    return f'It says "{title}: {text.strip()[:LONGEST]}"' + (f' and offers {buttons[-1].strip()}.' if buttons else '.')


def not_convertible(said):
    """The converter's last line, "<path of the program>: <why>", as a sentence of its own and what follows it."""
    last = (said.strip().splitlines() or [''])[-1]
    ends = [m.start() for m in re.finditer(': ', last)]
    end = next((at for at in ends if os.path.exists(last[:at])), None)  # a folder's name may have a colon too
    path, why = ('this program', last or 'it did not say why') if end is None else (last[:end], last[end + 2:])
    return f'Homeport cannot convert {os.path.basename(path)}.', f'{why[0].upper()}{why[1:]}{"" if why.endswith(".") else "."}'


def why_it_ended(code, output):
    """One or a few sentences: what the kit says of the stop, or what the game told the player last, or its own last words."""
    if stopped := STOPPED.findall(output):
        return f'It stopped: {stopped[-1]}.'
    if messages := MESSAGE.findall(output):
        title, text = messages[-1]
        return f'It showed the message "{title}: {text.strip()[-LONGEST:]}" and ended (exit code {code}).'
    if lost := LOST.findall(output):
        return f'It ended by itself with exit code {code}. Its last words: {lost[-1].strip()[-LONGEST:]}'
    if code == 0 and NO_STEAM in output:
        return 'It ended by itself after it asked for Steam. This copy seems to need Steam, which Homeport does not have: a copy that is sold without it may work.'
    if code < 0:
        return f'The Mac ended it (signal {-code}).'
    return f'It ended by itself with exit code {code}.' if code else 'It ended by itself before its picture was taken.'


def ended(code, output, most=1500):
    """The reason first, and then the end of what was written."""
    why, rest = why_it_ended(code, output), output[-most:].strip()
    return f'{why}\nexit {code}{": " + rest if rest else ""}'
