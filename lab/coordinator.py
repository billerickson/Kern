#!/usr/bin/env python3
"""Offline, test-only SHRINCSnet SD coordinator. No keys, lookup or broadcast."""

import argparse
import hashlib
from pathlib import Path
import struct
import sys

CHARSET = "qpzry9x8gf2tvdw0s3jn54khce6mua7l"
FRAME = struct.Struct("<4s32sIQQ32s32s")
MAGIC = b"KSN1"
SEQ = bytes.fromhex("fdffffff")
VERSION = bytes.fromhex("02000000")


def check(condition, message):
    if not condition:
        raise ValueError(message)


def decode(address):
    """Only canonical lowercase tb, witness v2, 32-byte program (BIP350)."""
    check(len(address) == 62 and address.startswith("tb1z"), "expected tb1z address")
    digits = [CHARSET.index(c) for c in address[3:]]
    mod = 1
    for digit in [3, 3, 0, 20, 2] + digits:  # expanded 'tb'
        top = mod >> 25
        mod = ((mod & 0x1ffffff) << 5) ^ digit
        for bit, g in enumerate((0x3b6a57b2, 0x26508e6d, 0x1ea119fa,
                                 0x3d4233dd, 0x2a1462b3)):
            if top >> bit & 1:
                mod ^= g
    check(mod == 0x2bc830a3, "bad Bech32m checksum")
    bits = "".join(f"{d:05b}" for d in digits[1:-6])
    check(bits[-4:] == "0000", "noncanonical padding")
    return int(bits[:-4], 2).to_bytes(32, "big")


def sha(data):
    return hashlib.sha256(data).digest()


def tag(name, data):
    return sha(sha(name.encode()) * 2 + data)


def fields(frame):
    magic, txid, index, value, fee, source, target = FRAME.unpack(frame)
    check(magic == MAGIC and any(txid) and index < 0xffffffff, "bad request or outpoint")
    check(0 < fee <= 100000 and fee + 330 <= value <= 2100000000000000,
          "invalid input, fee or output")
    check(any(source) and any(target), "empty program")
    prev = txid[::-1] + struct.pack("<I", index)
    out = struct.pack("<Q", value - fee) + b"\x22\x52\x20" + target
    return prev, value, fee, source, out


def make(receive, txid, index, amount, fee, destination):
    frame = FRAME.pack(MAGIC, bytes.fromhex(txid), index, amount, fee,
                       decode(receive), decode(destination))
    check(len(bytes.fromhex(txid)) == 32, "txid must have 32 bytes")
    fields(frame)
    return frame


def inspect(frame, raw):
    """Reconstruct every non-signature byte. Node still must verify the signature."""
    prev, value, fee, source, out = fields(frame)
    body = b"\x01" + prev + b"\x00" + SEQ + b"\x01" + out
    base = VERSION + body + bytes(4)
    prefix = VERSION + b"\x00\x01" + body + b"\x03\xfd\x92\x16"
    check(len(raw) == 5964 and raw.startswith(prefix + b"\xff"), "wrong transaction")
    pos = len(prefix) + 5777
    script = raw[pos+2:pos+53]
    check(script[:2] == b"\x31\x01" and script[-1] == 0xac, "bad leaf")
    leaf = tag("TapLeaf", b"\xc2\x33" + script)
    sibling = tag("TapLeaf", b"\xc2\x01\x6a")
    root = tag("TapBranch", b"".join(sorted([leaf, sibling])))
    check(root == source, "wrong source key")
    check(raw[pos:] == b"\x01\x33" + script + b"\x21\xc3" + sibling + bytes(4),
          "wrong signature type, control block or locktime")
    digest = tag("TapSighash", b"\x00\x01" + VERSION + bytes(4) + sha(prev)
                 + sha(struct.pack("<Q", value)) + sha(b"\x22\x52\x20" + root)
                 + sha(SEQ) + sha(out) + b"\x02" + bytes(4) + leaf
                 + b"\x01" + b"\xff"*4)
    return dict(txid=sha(sha(base))[::-1].hex(), wtxid=sha(sha(raw))[::-1].hex(),
                digest=digest.hex(), fee=fee, output=value-fee, vbytes=1562)


def read(path, size):
    with path.open("rb") as f:
        data = f.read(size + 1)
    check(len(data) == size, f"unexpected length for {path.name}")
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("card", type=Path, help="mounted SD root")
    cmd = parser.add_subparsers(dest="command", required=True)
    p = cmd.add_parser("request")
    p.add_argument("txid")
    for name in ("vout", "amount", "fee"):
        p.add_argument(name, type=int)
    p.add_argument("destination")
    cmd.add_parser("inspect")
    a = parser.parse_args()
    request = a.card / "REQUEST.BIN"
    signed = a.card / "SIGNED.TX"
    receive = read(a.card / "RECEIVE.TXT", 63).decode("ascii").rstrip("\n")
    if a.command == "request":
        check(not signed.exists(), "archive the prior SIGNED.TX first")
        frame = make(receive, a.txid, a.vout, a.amount, a.fee, a.destination)
        with request.open("xb") as f:
            f.write(frame)
        print(f"From {receive}\nTo {a.destination}\n{a.amount-a.fee} test sats, "
              f"fee {a.fee} ({a.fee/1562:.3f} sat/vB). Verify prevout separately.")
    else:
        frame = read(request, FRAME.size)
        check(fields(frame)[3] == decode(receive), "address mismatch")
        raw = read(signed, 5964)
        for key, value in inspect(frame, raw).items():
            print(key, value, file=sys.stderr)
        print("Structure only. Verify on the intended node before relay.", file=sys.stderr)
        print(raw.hex())


if __name__ == "__main__":
    try:
        main()
    except (ValueError, struct.error, OSError) as exc:
        sys.exit(str(exc))
