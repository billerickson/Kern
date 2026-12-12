"""Compare a no-input host executable with the pinned SHRINCS R1 implementation."""
import subprocess
import sys

from reference import answers, load_reference, require


def check_signer(program, r1):
    pk, pairs = answers(r1)
    result = subprocess.check_output([program])
    require(len(result) == 48 + 2 * 548, "fixture length")
    require(result[:48] == pk, "Kern and R1 public keys differ")
    for counter, (msg, expected) in enumerate(pairs):
        start = 48 + counter * 548
        actual = result[start:start + 548]
        require(actual == expected, f"signature mismatch at counter {counter}")
        require(r1.shrincs_verify(msg, actual, b"", pk), "R1 rejected C signature")
    print("PASS public key, 1096 signature bytes, C refusal checks and R1 verification")


if __name__ == "__main__":
    check_signer(sys.argv[1], load_reference(sys.argv[2]))
