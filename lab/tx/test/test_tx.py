"""Run with python3 lab/tx/test/test_tx.py. Requires cc and OpenSSL headers."""

import ctypes as c
from hashlib import sha256
from pathlib import Path
import struct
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


class Request(c.Structure):
    _fields_ = [
        ("txid", c.c_ubyte * 32),
        ("vout", c.c_uint32),
        ("amount", c.c_uint64),
        ("fee", c.c_uint64),
        ("destination", c.c_ubyte * 32),
    ]


def sample():
    req = Request(vout=257, amount=4_583_293, fee=2_925)
    req.txid[:] = bytes(range(32))
    req.destination[:] = bytes(range(32, 64))
    return req


def tx_parts(req):
    outpoint = bytes(req.txid)[::-1] + struct.pack("<I", req.vout)
    amount = struct.pack("<Q", req.amount)
    output = struct.pack("<Q", req.amount - req.fee) + b"\x22\x52\x20" + bytes(req.destination)
    return outpoint, amount, output


def reference_digest(pk, req):
    _, leaf, _, root = policy(pk)
    prev, amount, output = tx_parts(req)
    return tagged(
        "TapSighash",
        struct.pack("<BBII", 0, 1, 2, 0)
        + h(prev) + h(amount) + h(b"\x22\x52\x20" + root)
        + h(struct.pack("<I", 0xfffffffd)) + h(output)
        + struct.pack("<BI", 2, 0) + leaf + struct.pack("<BI", 1, 0xffffffff),
    )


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
        cls.codec.lab_digest.argtypes = [c.c_void_p, c.POINTER(Request), c.c_void_p]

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


    def test_digest(self):
        pk = bytes(range(48))
        req = sample()
        for req.amount, req.fee in [(331, 1), (4_583_293, 2_925), (2_100_000_000_000_000, 100_000)]:
            digest = c.create_string_buffer(32)
            self.assertEqual(self.codec.lab_digest(pk, req, digest), 0)
            self.assertEqual(digest.raw, reference_digest(pk, req))

    def test_invalid_request(self):
        pk = bytes(range(48))
        for field, value in [
            ("txid", (c.c_ubyte * 32)()), ("destination", (c.c_ubyte * 32)()),
            ("vout", 0xffffffff), ("amount", 2_100_000_000_000_001),
            ("amount", 0), ("amount", 2_925 + 329), ("fee", 0),
            ("fee", 100_001), ("fee", 2**64 - 1),
        ]:
            with self.subTest(field=field, value=value):
                req = sample()
                setattr(req, field, value)
                digest = c.create_string_buffer(32)
                self.assertLess(self.codec.lab_digest(pk, req, digest), 0)
                self.assertEqual(digest.raw, bytes(32))


if __name__ == "__main__":
    unittest.main()
