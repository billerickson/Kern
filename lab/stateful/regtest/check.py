"""Disposable private chain only. No arguments for keys, RPC or wallet files."""
import argparse
import ctypes as c
from decimal import Decimal
import json
import os
from pathlib import Path
from struct import pack
import subprocess

from lab.stateful.model.reservations import Session, SimNVS, StatelessRequired
from lab.tx.test.test_tx import Request, h, policy, reference_digest, reference_tx, tx_parts


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def rpc(command, *args):
    output = subprocess.check_output([
        "/tmp/bitcoin-cli", "-regtest", "-datadir=/tmp/data",
        "-rpcwait", "-rpcwaittimeout=10", command, *args,
    ], text=True, timeout=20).strip()
    return json.loads(output, parse_float=Decimal) if output.startswith(("[", "{")) else output


def sats(value):
    return value * 100_000_000


def identifier(raw):
    return h(h(raw))[::-1].hex()


def refuse(owner):
    def unexpected(_):
        raise RuntimeError("unreserved callback")
    try:
        owner.sign(unexpected)
    except StatelessRequired:
        return
    raise RuntimeError("unexpected reservation success")


def refusal_control():
    # Independent model-only control. No real key in this session.
    slot = SimNVS()
    owner = Session.fresh(os.urandom(48), store=slot)
    slot.committed = None
    refuse(owner)
    refuse(owner)
    owner.close()


def node_result(raw, req, size, weight):
    prev, _, output = tx_parts(req)
    stripped = (pack("<IB", 2, 1) + prev + pack("<BIB", 0, 0xfffffffd, 1)
                + output + bytes(4))
    txid, wtxid = identifier(stripped), identifier(raw)
    vsize = (weight + 3) // 4
    require(len(raw) == size and 3 * len(stripped) + len(raw) == weight, "wire size")
    decoded = rpc("decoderawtransaction", raw.hex())
    for name, expected in dict(txid=txid, hash=wtxid, size=size, vsize=vsize, weight=weight).items():
        require(decoded[name] == expected, name)
    changed = bytearray(raw)
    changed[96 + 40] ^= 1  # Both item lengths use three-byte CompactSize.
    bad, = rpc("testmempoolaccept", json.dumps([changed.hex()]))
    reason = bad.get("reject-reason", "")
    require(not bad["allowed"] and "Invalid SHRINCS signature" in reason, "wrong rejection")
    require(bad["txid"] == txid and bad["wtxid"] == identifier(changed) != wtxid,
            "mutation identifiers")
    good, = rpc("testmempoolaccept", json.dumps([raw.hex()]))
    require(good["allowed"] and good["txid"] == txid and good["wtxid"] == wtxid,
            "original rejected or mismatched")
    require(good["vsize"] == vsize and sats(good["fees"]["base"]) == req.fee == 2 * vsize,
            "fee accounting")
    require(rpc("sendrawtransaction", raw.hex()) == txid, "submit")
    block, = rpc("generatetoaddress", "1", rpc("getnewaddress"))
    mined, = [t for t in rpc("getblock", block, "2")["tx"] if t["txid"] == txid]
    require(mined["hash"] == wtxid, "unexpected mined witness")
    return dict(txid=txid, wtxid=wtxid, block=block, weight=weight, vsize=vsize,
                raw_bytes=size, fee=req.fee, changed_wtxid=bad["wtxid"], rejection=reason)


def trial(sequence):
    info = rpc("getblockchaininfo")
    require(info["chain"] == "regtest" and info["blocks"] == 0, "require fresh regtest")
    refusal_control()
    lib = c.CDLL("/tmp/lab.so")
    ptr = c.c_void_p
    lib.lab_keygen.argtypes = [ptr, ptr, ptr]
    lib.lab_digest.argtypes = [ptr, c.POINTER(Request), ptr]
    lib.u1_sign_fixture.argtypes = [ptr, ptr, c.c_uint, ptr]
    lib.lab_sign.argtypes = [ptr] * 4
    lib.lab_verify.argtypes = [ptr] * 3
    sk, public = c.create_string_buffer(82), c.create_string_buffer(48)
    # Integration fixture namespace. Never import wallet material.
    seed = os.urandom(16) + bytes(range(0xd0, 0xe0)) + os.urandom(16)
    require(lib.lab_keygen(seed, sk, public) == 0, "keygen")
    pk = public.raw
    root = policy(pk)[3]
    script = "5220" + root.hex()
    slot = SimNVS()
    owner = Session.fresh(pk, store=slot)
    prefix = b"K11-U1/" + pk
    require(slot.read() == prefix + b"\0", "initial state")
    rpc("createwallet", "disposable")
    rpc("generatetoaddress", "101", rpc("getnewaddress"))
    desc = rpc("getdescriptorinfo", f"raw({script})")["descriptor"]
    address, = rpc("deriveaddresses", desc)
    prev = rpc("sendtoaddress", address, "0.00100000")
    rpc("generatetoaddress", "1", rpc("getnewaddress"))
    outputs = rpc("gettransaction", prev, "false", "true")["decoded"]["vout"]
    index, = [o["n"] for o in outputs if o["scriptPubKey"]["hex"] == script]
    amount = 100000
    trace, spends = [], []

    def state():
        record = slot.read()
        require(slot.pending is None and record in (prefix + b"\0", prefix + b"\1", prefix + b"X"),
                "unknown reservation state")
        return {0: "0", 1: "1", ord("X"): "exhausted"}[record[-1]]

    # Each entry names the expected compact counter, or a stateless operation.
    order = [0, 1, None] if sequence == "k13" else [None, 0, None, 1, None, None]
    for expected in order:
        size, weight = (5964, 6246) if expected is None else (735, 1017)
        before = state()
        require(before == ["0", "1", "exhausted"][len(trace)], "state before operation")
        coin = rpc("gettxout", prev, str(index))
        require(coin["confirmations"] > 0 and coin["scriptPubKey"]["hex"] == script
                and sats(coin["value"]) == amount, "prevout mismatch")
        req = Request(vout=index, amount=amount, fee=2 * ((weight + 3) // 4))
        req.destination[:] = root
        req.txid[:] = bytes.fromhex(prev)
        digest = c.create_string_buffer(32)
        require(lib.lab_digest(pk, c.byref(req), digest) == 0
                and digest.raw == reference_digest(pk, req), "sighash")

        def compact(counter):
            require(counter == expected == len(trace) and slot.pending is None and
                    slot.read() == prefix + [b"\1", b"X"][counter], "reservation order")
            trace.append(counter)
            result = c.create_string_buffer(548)
            require(lib.u1_sign_fixture(sk, digest, counter, result) == 0, "compact signing")
            require(result.raw[0] == 254 and result.raw[17] == 1-counter, "wrong leaf")
            return result.raw

        if expected is not None:
            sig = owner.sign(compact)
        else:
            if before == "exhausted":
                require(trace == [0, 1] and sum(t["leaf"] is not None for t in spends) == 2,
                        "exhaustion unconfirmed")
                refuse(owner)
            result = c.create_string_buffer(5777)
            require(lib.lab_sign(sk, digest, os.urandom(16), result) == 0
                    and lib.lab_verify(pk, digest, result) == 0 and result.raw[0] == 255,
                    "stateless signature")
            sig = result.raw
        after = state()
        require(after == (before if expected is None else ["1", "exhausted"][expected]),
                "unexpected state transition")
        raw = reference_tx(pk, req, sig)
        require(raw[96:96+len(sig)] == sig, "signature offset")
        report = node_result(raw, req, size, weight)
        report.update(prevout=f"{prev}:{index}", input_sats=amount, digest=digest.raw.hex(),
                      signature_bytes=len(sig), leaf=sig[17] if expected is not None else None)
        if sequence == "mixed":
            report.update(before=before, after=after)
        spends.append(report)
        prev, index, amount = report["txid"], 0, amount - req.fee
    require(trace == [0, 1] and state() == "exhausted", "final reservations")
    owner.close()
    last = rpc("gettxout", prev, "0")
    require(last["scriptPubKey"]["hex"] == script and sats(last["value"]) == amount,
            "final self-spend")
    return dict(chain="regtest", program=root.hex(), model_callbacks=trace, spends=spends)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("sequence", choices=["k13", "mixed"], nargs="?", default="k13")
    args = parser.parse_args()
    require(os.geteuid() != 0 and set(os.listdir("/sys/class/net")) == {"lo"},
            "use the isolated runner")
    require(Path("/tmp/data").is_dir() and not list(Path("/tmp/data").iterdir()),
            "empty data directory required")
    with subprocess.Popen(["/tmp/bitcoind", "-datadir=/tmp/data", "-regtest", "-listen=0",
                           "-dnsseed=0", "-testactivationheight=p2mr@1", "-fallbackfee=0.00002",
                           "-printtoconsole=0"], stdout=subprocess.DEVNULL) as node:
        try:
            report = trial(args.sequence)
        finally:
            node.terminate()
            try:
                node.wait(timeout=10)
            except subprocess.TimeoutExpired:
                node.kill()
                raise
    require(node.returncode == 0, "unexpected daemon shutdown")
    print(json.dumps(report, indent=2))
