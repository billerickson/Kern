"""Run with python3 lab/tx/test/test_tx.py. Requires cc and OpenSSL headers."""

import argparse
import ctypes as c
from hashlib import sha256
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

HERE = Path(__file__).resolve().parent
NODE_SRC = None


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


def compact(data):
    n = len(data)
    return (bytes([n]) if n < 253 else struct.pack("<BH", 253, n)) + data


def reference_tx(pk, req, sig):
    script, _, sibling, _ = policy(pk)
    prev, _, output = tx_parts(req)
    return (
        struct.pack("<IBBB", 2, 0, 1, 1)
        + prev + struct.pack("<BIB", 0, 0xfffffffd, 1) + output
        + b"\x03" + compact(sig + b"\x01") + compact(script)
        + compact(b"\xc3" + sibling) + struct.pack("<I", 0)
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
        cls.codec.lab_serialize.argtypes = [
            c.c_void_p, c.POINTER(Request), c.c_void_p, c.c_void_p
        ]
        cls.codec.replay.argtypes = [
            c.c_void_p, c.c_void_p, c.POINTER(Request),
            c.c_void_p, c.c_void_p, c.c_void_p
        ]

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

    def test_serialize(self):
        pk = bytes(range(48))
        req = sample()
        sig = b"\xff" + bytes(range(256)) * 22 + bytes(144)
        raw = c.create_string_buffer(b"\x55" * 6000, 6000)
        for bad in (None, bytes(5777), b"\xfe" + sig[1:]):
            self.assertLess(self.codec.lab_serialize(pk, req, bad, raw), 0)
            self.assertEqual(raw.raw, b"\x55" * 6000)
        n = self.codec.lab_serialize(pk, req, sig, raw)
        self.assertEqual(n, 5964)
        self.assertEqual(raw.raw[:n], reference_tx(pk, req, sig))
        self.assertEqual(raw.raw[n:], b"\x55" * 36)

    def test_block_1100(self):
        # One confirmed self-spend. The prevout amount comes from the explorer.
        tx = bytes.fromhex((HERE / "block1100.hex").read_text())
        txid = "ef816ad593120fe63e892e59236e964fd4b6401595013e02707ec5826c805a09"
        wtxid = "dc891d54b7c6bc1efe2b7bc3c2dda3042a78cc79a90cca6220cebd7ba0d7d897"
        base = tx[:4] + tx[6:92] + tx[-4:]
        self.assertEqual(h(h(base))[::-1].hex(), txid)
        self.assertEqual(h(h(tx))[::-1].hex(), wtxid)
        self.assertEqual(len(base) * 3 + len(tx), 6246)
        self.assertEqual(tx[92:96], bytes.fromhex("03fd9216"))
        req = Request(vout=0, amount=4_583_293, fee=2_925)
        req.txid[:] = tx[7:39][::-1]
        req.destination[:] = tx[60:92]
        self.assertEqual(req.amount - req.fee, int.from_bytes(tx[49:57], "little"))
        sig = tx[96:5873]
        self.assertEqual(tx[5873:5877], bytes.fromhex("01333101"))
        pk = tx[5877:5925]
        self.assertEqual(tx[5925:5928], bytes.fromhex("ac21c3"))
        sibling = tx[5928:-4]
        digest, raw = c.create_string_buffer(32), c.create_string_buffer(6000)
        n = self.codec.replay(pk, sibling, req, sig, digest, raw)
        self.assertEqual(n, len(tx))
        self.assertEqual(raw.raw[:n], tx)
        self.assertEqual(
            digest.raw.hex(),
            "b3f99067be8568b1d2a3871cb135bb96c5aef8c2a1c2742504b5b84f4ebfc696",
        )
        # The control path is part of the spent script and hence the digest.
        local = c.create_string_buffer(32)
        self.assertEqual(self.codec.lab_digest(pk, req, local), 0)
        self.assertNotEqual(local.raw, digest.raw)
        if NODE_SRC:
            with tempfile.TemporaryDirectory() as work:
                check = Path(work) / "node"
                subprocess.run([
                    "c++", "-std=c++20", "-DDISABLE_OPTIMIZED_SHA256",
                    "-I", NODE_SRC, HERE / "node.cpp",
                    NODE_SRC / "crypto/sha256.cpp", NODE_SRC / "crypto/shrincs.cpp",
                    "-o", check,
                ], check=True)
                subprocess.run([check], input=pk + digest.raw + sig + local.raw, check=True)
        self.assertLess(self.codec.replay(pk, bytes(32), req, sig, digest, raw), 0)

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
                buf = c.create_string_buffer(6000)
                sig = b"\xff" + bytes(5776)
                self.assertLess(self.codec.lab_serialize(pk, req, sig, buf), 0)
                self.assertEqual(buf.raw, bytes(6000))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument("--node-src", type=Path)
    opts, rest = parser.parse_known_args()
    NODE_SRC = opts.node_src
    unittest.main(argv=[__file__] + rest)
