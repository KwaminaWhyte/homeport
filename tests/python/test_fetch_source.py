"""app/fetch_source.sh: a source comes whole or not at all, also when the connection is lost on the way."""
import hashlib
import os
import subprocess
import tempfile
import unittest

SCRIPT = os.path.join(os.path.dirname(__file__), '..', '..', 'app', 'fetch_source.sh')
WHOLE = b'all of it\n'
# In place of curl: the first LOST calls write a piece and fail, or with QUIET say that all went well.
CURL = '''#!/bin/bash
while [ "$1" != -o ]; do shift; done
echo call >> "$LOG"
if [ "$(wc -l < "$LOG")" -le "$LOST" ]; then printf 'all o' > "$2"; exit "${QUIET:-56}"; fi
printf 'all of it\\n' > "$2"
'''


class Fetching(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.file, self.log = (os.path.join(self.folder.name, n) for n in ('source.tar', 'log'))
        curl = os.path.join(self.folder.name, 'curl')
        with open(curl, 'w', encoding='utf-8') as f:
            f.write(CURL)
        os.chmod(curl, 0o755)

    def fetch(self, lost, **more):
        env = {**os.environ, 'PATH': self.folder.name + ':' + os.environ['PATH'], 'LOG': self.log, 'LOST': str(lost), 'FETCH_WAIT': '0', **more}
        done = subprocess.run([SCRIPT, self.file, hashlib.sha256(WHOLE).hexdigest(), 'https://example.org/source.tar'], env=env,
                              capture_output=True, text=True, check=False)
        calls = open(self.log, encoding='utf-8').read().count('call') if os.path.exists(self.log) else 0
        there = open(self.file, 'rb').read() if os.path.exists(self.file) else None
        self.assertFalse(os.path.exists(self.file + '.part'))
        return done, calls, there

    def test_a_lost_connection_is_tried_again(self):
        done, calls, there = self.fetch(2)
        self.assertEqual((done.returncode, calls, there), (0, 3, WHOLE), done.stderr)

    def test_a_piece_is_noticed_when_curl_says_nothing(self):
        done, calls, there = self.fetch(1, QUIET='0')
        self.assertEqual((done.returncode, calls, there), (0, 2, WHOLE), done.stderr)

    def test_a_piece_of_an_earlier_build_is_replaced(self):
        with open(self.file, 'wb') as f:
            f.write(b'all')
        done, calls, there = self.fetch(0)
        self.assertEqual((done.returncode, calls, there), (0, 1, WHOLE), done.stderr)

    def test_a_whole_file_is_not_fetched_again(self):
        with open(self.file, 'wb') as f:
            f.write(WHOLE)
        self.assertEqual(self.fetch(0)[1], 0)

    def test_it_gives_up_and_says_why(self):
        done, calls, there = self.fetch(9)
        self.assertEqual((done.returncode, calls, there), (1, 3, None))
        self.assertIn('https://example.org/source.tar could not be fetched', done.stderr)


if __name__ == '__main__':
    unittest.main()
