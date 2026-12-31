#!/usr/bin/env python3
"""The Unity Mono icall metadata reader: primitive signatures, this, and stack argument sizes."""
import os, sys, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'convert', 'unity'))
os.path.join(ROOT, 'app') not in sys.path and sys.path.insert(0, os.path.join(ROOT, 'app'))
import icall_model as M
import unity


class UnityIcalls(unittest.TestCase):
    def test_primitive_signature(self):
        # static int M(float, double, int*) with a three-byte signature
        sig = bytes([0x00, 0x03, 0x08, 0x0c, 0x0d, 0x0f, 0x08])
        ret, args, hasthis, generic = M.parse_method_sig(M.Reader(sig), None, None)
        self.assertEqual((ret.kind, ret.size, hasthis, generic), ('i', 4, False, False))
        self.assertEqual([(a.kind, a.size) for a in args], [('r4', 4), ('r8', 8), ('i', 8)])

    def test_instance_signature_adds_this(self):
        sig = bytes([0x20, 0x01, 0x01, 0x08])
        ret, args, hasthis, generic = M.parse_method_sig(M.Reader(sig), None, None)
        self.assertEqual((ret.kind, hasthis, generic), ('void', True, False))
        self.assertEqual([(a.kind, a.size, a.name) for a in args], [('i', 8, 'this'), ('i', 4, '')])

    def test_runtime_by_unity_year(self):
        self.assertEqual(unity.runtime_for(2021, 3), '2021.3')
        self.assertEqual(unity.runtime_for(6000, 0), '6000.0')
        self.assertIsNone(unity.runtime_for(0, 0))


if __name__ == '__main__':
    unittest.main()
