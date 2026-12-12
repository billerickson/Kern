"""Compare the two public examples at every independently supplied boundary."""
import csv
import hashlib
from pathlib import Path
import subprocess
import sys


def rows(filename):
    with Path(__file__).with_name(filename).open() as f:
        return list(csv.DictReader(f))


def check(actual, expected, label):
    if actual != expected:
        raise ValueError(f"{label} expected {expected}, got {actual}")


def fingerprint(data):
    return hashlib.sha256(data).hexdigest()


keys = []
for depth, program in enumerate(sys.argv[1:]):
    case = f"KAT-U{depth}"
    data = subprocess.check_output([program])
    pk, sig = data[:48], data[48:]
    keys.append(pk)
    answer, = [r for r in rows("kern.csv") if r["id"] == case]
    check(pk.hex(), answer["public_key_hex"], case)
    check(len(sig), int(answer["signature_bytes"]), case)
    check(fingerprint(sig), answer["signature_sha256"], case)
    components = [r for r in rows("checkpoints.csv") if r["id"] == case]
    names = ["indicator", "R", "FORS", *(f"XMSS{i}" for i in range(5)),
             "pk_seed", "sl_root", "sf_root"]
    check([r["component"] for r in components], names, case)
    for i, r in enumerate(components):
        part = sig if i < 8 else pk
        a, b = int(r["start_inclusive"]), int(r["end_exclusive"])
        check(fingerprint(part[a:b]), r["sha256"], f"{case} {names[i]}")
    print(case, "matched full public key, signature SHA-256 and 11 checkpoints")
u0, u1 = keys
check(u0[:32], u1[:32], "shared seed and stateless root")
check(u0[32:] != u1[32:], True, "distinct stateful roots")
