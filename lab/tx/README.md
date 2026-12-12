# One stateless Delving spend

[Issue 2](https://github.com/billerickson/Kern/issues/2) asks whether a small offline signer can reconstruct a real SHRINCSnet transaction without accepting an arbitrary host digest. This codec covers one specific script and transaction shape. Use disposable test keys exclusively.

## The input policy

Take the 48-byte public key `K` from the signer. Follow the [pinned node's P2MR rules](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/doc/p2mr-pqc.md#L33-L118). Let `T(tag, x)` mean SHA256 of two copies of SHA256 of the ASCII tag, followed by the payload `x` inside that outer hash. All constants here are hex bytes.

```text
script   = 31 01 || K || ac
leaf     = T("TapLeaf", c2 33 || script)
sibling  = T("TapLeaf", c2 01 6a)
root     = T("TapBranch", min(leaf, sibling) || max(leaf, sibling))
control  = c3 || sibling
prevout  = 52 20 || root
```

The sibling is an OP_RETURN script. At depth zero the [interpreter](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/src/script/interpreter.cpp#L2416-L2439) would skip the Delving signature check. The second leaf forces a depth-one tree without requiring another signing key. Bytewise sorting handles either branch order. Encode the root as a Bech32m witness version 2 address with HRP `tb`. The address cannot identify which test network enforces this policy.

## Request and witness

The caller parses the request into [lab_request](lab_tx.h), checks the destination address and presents the details for approval. The offline device cannot look up the input. The networked coordinator must check its chain, spendability, amount and script against the selected outpoint. The signature commits to that amount and to the signer's reconstructed script.

| Field | Codec rule |
| --- | --- |
| Input | One nonzero display-order txid, serialized reversed, and an unsigned 32-bit index below `ffffffff` |
| Amount | At most 2,100,000,000,000,000 satoshis |
| Fee | 1 through 100,000 satoshis, absolute |
| Destination | One nonzero 32-byte v2 witness program |
| Output value | Amount less fee, at least 330 satoshis |
| Header | Version 2, sequence `fffffffd` (replaceable), locktime zero |

The fee cap and minimum output are lab policy. Check current relay fees on the node before choosing a fee. A transaction here is 5,964 bytes including witness, 94 stripped bytes, 6,246 weight units and 1,562 virtual bytes after rounding up. A 1 sat/vB target would cost 1,562 test satoshis.

`lab_digest` constructs the [BIP 342 extension](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/src/script/interpreter.cpp#L1701-L1799) with no annex, no code separator, key version 1 and SIGHASH_ALL. Sign the digest with empty context. Independently verify that signature before returning the result. `lab_serialize` expects a 5,777-byte stateless signature starting with `ff` and writes a three-item witness. It appends `01` to the signature, then emits the script and control block. The [node rejects an explicit zero suffix](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/src/script/interpreter.cpp#L2034-L2051).

## Reproduce the checks

Run from the repository root on Linux with Python 3, a C11 compiler and OpenSSL development headers.

```sh
python3 lab/tx/test/test_tx.py -v
```

To include actual signature verification, supply a reviewed checkout of [the pinned node](https://github.com/shrincsnet/bitcoin-dev/tree/52785a92f5cbfa7af4be66354b151d7717b0b38f) in an isolated build environment with a C++20 compiler. The optional flag compiles and runs that source. It requires only the node's `src/crypto/{shrincs,sha256}.{cpp,h}`, `src/crypto/common.h` and `src/compat/{byteswap,endian}.h`.

```sh
set -eu
test "$(git -C "$NODE" rev-parse HEAD)" = 52785a92f5cbfa7af4be66354b151d7717b0b38f
python3 lab/tx/test/test_tx.py --node-src "$NODE/src" -v
```

On 12 December 2026 all five host tests passed. The independent Python encoder matched the fixed policy's digest and full serialization with a synthetic signature. [The public block 1100 fixture](test/block1100.hex) is [the explorer's raw transaction](https://mempool.shrincsnet.com/api/tx/ef816ad593120fe63e892e59236e964fd4b6401595013e02707ec5826c805a09/hex) with line wrapping. The [decoded prevout](https://mempool.shrincsnet.com/api/tx/ef816ad593120fe63e892e59236e964fd4b6401595013e02707ec5826c805a09) supplies the 4,583,293 satoshi input amount. The transaction returns 4,580,368 satoshis to the same script.

The historical witness uses a different sibling. Only the [test harness](test/host.c) can supply that sibling to the internal tree builder. With it the C codec reproduced the transaction byte for byte. The isolated node verifier accepted the resulting digest `b3f99067be8568b1d2a3871cb135bb96c5aef8c2a1c2742504b5b84f4ebfc696` and the historical signature. It rejected changes to the sibling policy, context and signature individually. Full script execution, mempool acceptance and hardware behavior require separate tests.
