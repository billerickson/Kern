"""Pin the public U1 answers before comparing a signer or node implementation."""
import hashlib
import importlib.util
from pathlib import Path
import sys

R1_SHA256 = "37fd6d8a771bafaf73ab1baf4524ca7d17f482d6e8128be27427c14701e13020"
PUBLIC_KEY = bytes.fromhex(
    "c0c1c2c3c4c5c6c7c8c9cacbcccdcecf"
    "b05e82aa3680ec9b114feb61eeed497b"
    "b9415195cd973185e57e36a33f71bcb0"
)
SIG_SHA256 = [
    "b9328819e652d791c63a92953eb0e2228ddf05384ab4c45c1361fa85d9aac83d",
    "f7bd393874d1d28d7d0e62b12dd15b8fc9f82a67d592bbc34b5dba35d09b9f1e",
]


def require(condition, label):
    if not condition:
        raise ValueError(label)


def load_reference(path):
    data = Path(path).read_bytes()
    require(hashlib.sha256(data).hexdigest() == R1_SHA256, "R1 hash mismatch")
    module = importlib.util.module_from_spec(
        importlib.util.spec_from_loader("shrincs_r1", loader=None)
    )
    sys.modules[module.__name__] = module
    exec(compile(data, str(path), "exec"), module.__dict__)
    return module


def answers(r1):
    seed = bytes(range(0xA0, 0xD0))
    sk, pk = r1.shrincs_keygen(seed, b"\x00\x01")
    require(pk == PUBLIC_KEY, "U1 public key")
    pairs = []
    for counter in (0, 1):
        digest = bytes(range(32 * counter, 32 * counter + 32))
        sig = r1.shrincs_sign(digest, b"", sk, counter, None)
        require(len(sig) == 548 and sig[0] == 254, "height or length")
        require(sig[17] == 1 - counter, "leaf order")
        require(hashlib.sha256(sig).hexdigest() == SIG_SHA256[counter], "signature")
        require(r1.shrincs_verify(digest, sig, b"", pk), "R1 verification")
        pairs.append((digest, sig))
        print(f"R1 counter {counter}, leaf {sig[17]}, grind {int.from_bytes(sig[18:20], 'big')}")
    require(r1.shrincs_sf_leaf_select(sk[64:66], 2) is None, "leaf exhaustion")
    return pk, pairs


if __name__ == "__main__":
    answers(load_reference(sys.argv[1]))
