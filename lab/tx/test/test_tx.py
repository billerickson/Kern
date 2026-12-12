"""Run with python3 lab/tx/test/test_tx.py. Requires cc and OpenSSL headers."""

import ctypes as c
from hashlib import sha256
from pathlib import Path
import subprocess
import tempfile
import unittest

HERE = Path(__file__).resolve().parent


def h(data):
    return sha256(data).digest()


def tagged(tag, data):
    return h(2 * h(tag.encode("ascii")) + data)


def policy(pk):
    script = b"\x31\x01" + pk + b"\xac"
    leaf = tagged("TapLeaf", b"\xc2\x33" + script)
    sibling = tagged("TapLeaf", b"\xc2\x01\x6a")
    root = tagged("TapBranch", b"".join(sorted((leaf, sibling))))
    return script, leaf, sibling, root


class LabTx(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        tmp = tempfile.TemporaryDirectory()
        cls.addClassCleanup(tmp.cleanup)
        lib = Path(tmp.name) / "host.so"
        subprocess.run([
            "cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-pedantic",
            "-shared", "-fPIC", str(HERE / "host.c"), "-lcrypto", "-o", str(lib)
        ], check=True)
        cls.codec = c.CDLL(str(lib))
        cls.codec.lab_root.argtypes = [c.c_void_p, c.c_void_p]
        cls.codec.lab_root.restype = None

    def test_commitment(self):
        orders = set()
        for value in range(16):
            pk = bytes([value]) * 48
            _, leaf, sibling, root = policy(pk)
            orders.add(leaf < sibling)
            result = c.create_string_buffer(32)
            self.codec.lab_root(pk, result)
            self.assertEqual(result.raw, root)
        self.assertEqual(orders, {True, False})


if __name__ == "__main__":
    unittest.main()
