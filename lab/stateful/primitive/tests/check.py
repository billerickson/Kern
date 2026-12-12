"""Compare public test outputs against the R1 draft and SHRINCSnet verifier."""
from pathlib import Path
import subprocess
import sys

from reference import answers, load_reference, require


def check_guard(cc):
    result = subprocess.run(
        [cc, "-DESP_PLATFORM", "-fsyntax-only", "-x", "c", "-"],
        cwd=Path(__file__).resolve().parent.parent,
        input=b'#include "u1.h"\n',
        capture_output=True,
    )
    require(result.returncode != 0 and b"U1 raw-counter fixtures are host-only"
            in result.stderr, "ESP_PLATFORM guard")
    print("PASS ESP_PLATFORM compilation refused")


def flip(data, offset):
    return data[:offset] + bytes([data[offset] ^ 1]) + data[offset + 1:]


def check_signer(program, r1, node):
    pk, pairs = answers(r1)
    result = subprocess.check_output([program])
    require(len(result) == 48 + 2 * 548, "fixture length")
    require(result[:48] == pk, "Kern and R1 public keys differ")
    for counter, (msg, expected) in enumerate(pairs):
        start = 48 + counter * 548
        actual = result[start:start + 548]
        require(actual == expected, f"signature mismatch at counter {counter}")
        verify = r1.shrincs_verify
        require(verify(msg, actual, b"", pk), "R1 rejected C signature")
        require(not verify(msg, actual, b"\x00", pk), "one-byte context")
        require(not verify(msg, actual[:-1], b"", pk), "truncation")
        require(not verify(flip(msg, 0), actual, b"", pk), "changed digest")
        for i in (0, 16, 32):
            require(not verify(msg, actual, b"", flip(pk, i)), f"key byte {i}")
        for i in (0, 1, 17, 18, 19, 20, 531, 532, 547):
            require(not verify(msg, flip(actual, i), b"", pk), f"signature byte {i}")
        subprocess.run([node], input=pk + msg + actual, check=True)
    print("PASS public key, 1096 signature bytes, C refusal checks and R1 verification")


if __name__ == "__main__":
    check_guard(sys.argv[4])
    check_signer(sys.argv[1], load_reference(sys.argv[2]), sys.argv[3])
