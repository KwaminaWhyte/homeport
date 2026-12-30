"""Microsoft's libraries, which Homeport does not convert: their terms do not allow it. What it has of its own for them is the kit's
(is_bridged_library in convert/convert.py). A game that does not start without another one is told so before anything is built."""
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path += [os.path.join(HERE, place) for place in ('convert', '../convert', '../convert/translate')]     # in the app, and in the source
import microsoft


def refusal(names):
    """(what, more) for the window."""
    what, _, more = microsoft.lacking(names).partition('. ')
    return what + '.', more


def needed(capture, environment, exe, modules):
    """What the program and the DLLs that its recipe names ask Microsoft for at their start. `capture` runs a program, as make_game.py's does."""
    _, out, _ = capture([sys.executable, '-IB', os.path.join(HERE, 'convert_alone.py'), '--lacking', exe, *modules], environment, None)
    try:
        return json.loads(out.splitlines()[-1])
    except (ValueError, IndexError):
        return []   # the converter says what is wrong


def named(recipe, modules):
    """Those of the modules that the recipe asks for by name. The game may do without one that only a pattern found."""
    names = {os.path.basename(p).lower() for p in recipe.get('modules', []) if not set(p) & set('*?[')}
    return [m for m in modules if os.path.basename(m).lower() in names]
