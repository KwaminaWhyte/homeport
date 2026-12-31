"""Room on the disk: checks before anything is written, copies that take none, and unpacked games that are kept for the next time."""
import collections, os, subprocess, sys, tempfile, unittest
from unittest import mock

APP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../app')
sys.path.insert(0, APP)
import room


class Problem(Exception):
    def __init__(self, text, detail='', mac=False):
        super().__init__(text)
        self.detail, self.mac = detail, mac


Usage = collections.namedtuple('Usage', 'total used free')


class Room(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = os.path.realpath(temp.name)

    def write(self, path, data=b'game'):
        path = os.path.join(self.base, path)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, 'wb') as f:
            f.write(data)
        return path

    def free(self, size):
        return mock.patch.object(room.shutil, 'disk_usage', return_value=Usage(1 << 50, 0, size))

    def test_too_little_room_is_said_with_numbers(self):
        with self.free(12 << 30):
            room.need(11 << 30, self.base, 'A Game', Problem)
            with self.assertRaises(Problem) as caught:
                room.need(12 << 30, self.base, 'A Game', Problem)
        self.assertEqual((str(caught.exception), caught.exception.mac), ('There is not enough room on your Mac for A Game.', True))
        self.assertIn('It needs 14.0 GB free, and 12.9 GB are.', caught.exception.detail)

    def test_a_copy_has_the_data_and_nothing_else(self):
        source = self.write('from/big', os.urandom(3 << 20))
        subprocess.run(['/usr/bin/xattr', '-w', 'com.apple.quarantine', '0081;0;Test;', source], check=True)
        os.chmod(source, 0o500)
        target = os.path.join(self.base, 'to')
        room.copy_file(source, target)
        with open(source, 'rb') as a, open(target, 'rb') as b:
            self.assertEqual(a.read(), b.read())
        self.assertNotIn('quarantine', subprocess.run(['/usr/bin/xattr', target], capture_output=True, text=True).stdout)
        self.assertEqual(os.stat(target).st_mode & 0o777, 0o644)
        with open(target, 'r+b') as f:
            f.write(b'changed')
        with open(source, 'rb') as f:
            self.assertNotEqual(f.read(7), b'changed')

    def test_a_large_copy_takes_no_room(self):
        source = self.write('large', os.urandom(64 << 20))
        with mock.patch.object(room.shutil, 'copyfile', side_effect=AssertionError('copied in full')):
            room.copy_file(source, os.path.join(self.base, 'shared'))
        with mock.patch.object(room, '_c') as c:        # a disk that cannot share
            c.clonefile.return_value = -1
            room.copy_file(source, os.path.join(self.base, 'full'))
        self.assertEqual(os.path.getsize(os.path.join(self.base, 'full')), 64 << 20)

    def keep(self, kept, package, size=10):
        loose = os.path.dirname(self.write(f'loose-{os.path.basename(package)}/Game.exe', b'x' * size))
        with self.free(100 << 30):
            return kept.keep(package, loose, ['Opened it.'])

    def test_what_was_unpacked_is_found_again(self):
        kept, package = room.Kept(os.path.join(self.base, 'kept')), self.write('setup.exe')
        self.assertIsNone(kept.find(package))
        self.assertTrue(self.keep(kept, package))
        self.assertFalse(os.path.exists(os.path.join(self.base, 'loose-setup.exe')))     # moved, not copied
        place, trail = kept.find(package)
        self.assertEqual((os.listdir(place), trail), (['Game.exe'], ['Opened it.']))
        self.write('setup.exe', b'another')
        self.assertIsNone(kept.find(package))           # it is not the same package any more

    def test_one_that_is_not_whole_goes(self):
        kept, package = room.Kept(os.path.join(self.base, 'kept')), self.write('setup.exe')
        self.keep(kept, package)
        os.truncate(os.path.join(kept.find(package)[0], 'Game.exe'), 3)
        self.assertIsNone(kept.find(package))
        self.assertEqual(os.listdir(kept.folder), [])

    def test_the_oldest_go_first(self):
        kept, packages = room.Kept(os.path.join(self.base, 'kept')), [self.write(f'{n}.exe', b'%d' % n) for n in range(4)]
        for at, package in enumerate(packages[:3]):
            self.keep(kept, package, 100)
            os.utime(os.path.join(kept.folder, kept.key(package), 'about.json'), (at + 1, at + 1))
        kept.find(packages[0])      # used just now
        with mock.patch.object(room, 'MOST', 300):
            self.keep(kept, packages[3], 100)
            self.assertFalse(self.keep(kept, packages[1], 301))
        self.assertEqual([bool(kept.find(p)) for p in packages], [True, False, True, True])
        with self.free(room.LEAST_FREE):
            kept.make_room(self.base)
        self.assertIsNotNone(kept.find(packages[0]))
        with self.free(room.LEAST_FREE - 1):
            kept.make_room(self.base)
        self.assertEqual(os.listdir(kept.folder), [])

    def test_not_when_the_disk_is_nearly_full_or_nobody_wants_it(self):
        package, loose = self.write('setup.exe'), os.path.dirname(self.write('loose/Game.exe'))
        with self.free(room.LEAST_FREE - 1):
            self.assertFalse(room.Kept(os.path.join(self.base, 'kept')).keep(package, loose, []))
        self.assertFalse(room.Kept(None).keep(package, loose, []))
        self.assertIsNone(room.Kept(None).find(package))
        self.assertTrue(os.path.exists(loose))


if __name__ == '__main__':
    unittest.main()
