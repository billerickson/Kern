"""Cross-check two public K13 or K14 summaries without a node or a signing key."""
import argparse
import json
from pathlib import Path


def check(report, *, mixed=False):
    if report["chain"] != "regtest" or report["model_callbacks"] != [0, 1]:
        raise ValueError("unexpected chain or reservation sequence")
    if len(bytes.fromhex(report["program"])) != 32:
        raise ValueError("program length")
    amount = 100_000
    previous = None
    leaves = [None, 1, None, 0, None, None] if mixed else [1, 0, None]
    status = "0"
    for t, leaf in zip(report["spends"], leaves, strict=True):
        if mixed:
            successor = {None: status, 1: "1", 0: "exhausted"}[leaf]
            if (t["before"], t["after"]) != (status, successor):
                raise ValueError("unexpected counter history")
            status = successor
        # Stripped tx, then marker/flag and three length-prefixed stack items.
        base = 4 + 1 + 41 + 1 + 43 + 4
        sig = 5777 if leaf is None else 548
        extra = 2 + 1 + (3 + sig + 1) + (1 + 51) + (1 + 33)
        weight = base * 4 + extra
        vsize = (weight + 3) // 4
        expected = dict(leaf=leaf, input_sats=amount, signature_bytes=sig,
                        raw_bytes=base + extra, weight=weight, vsize=vsize, fee=2*vsize)
        for field, value in expected.items():
            if t[field] != value:
                raise ValueError(f"{field} expected {value}")
        if previous and t["prevout"] != previous + ":0":
            raise ValueError("broken spend chain")
        if t["changed_wtxid"] == t["wtxid"] or "Invalid SHRINCS signature" not in t["rejection"]:
            raise ValueError("missing negative control")
        previous = t["txid"]
        amount -= t["fee"]
    return amount


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--mixed", action="store_true")
    parser.add_argument("reports", type=Path, nargs=2)
    args = parser.parse_args()
    a, b = [json.loads(p.read_text()) for p in args.reports]
    if a["program"] == b["program"]:
        raise ValueError("expected different programs")
    for report in (a, b):
        print(report["program"], check(report, mixed=args.mixed), "test sats left")
