import os
import re
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def xaudio2_headers():
    """Interface -> method names from the kit's XAudio2 headers, whose tables are made of macros in macros: the C preprocessor puts them together."""
    expected = {}
    for name in ('xaudio2.h', 'xapo.h'):
        with open(os.path.join(ROOT, 'kit/src/platform/posix/include', name), encoding='utf-8') as source:
            text = re.sub(r'^\s*#\s*include\b.*$', '', source.read(), flags=re.M)
        text = subprocess.run(['cc', '-E', '-P', '-x', 'c', '-'], input=text, capture_output=True, text=True, check=True).stdout
        for interface, body in re.findall(r'DECLARE_INTERFACE_?\s*\(\s*(\w+)[^)]*\)\s*\{(.*?)\}\s*;', text, flags=re.S):
            expected[interface] = re.findall(r'STDMETHOD(?:_\s*\([^,]+,\s*|\s*\(\s*)(\w+)\s*\)', body)
    expected['IXAudio2_3'] = expected['IXAudio2_7']  # that of 2.0 to 2.3 only gives other voices
    return expected
