# K12 · Two compact signatures from a U1 key

[Issue #20](https://github.com/billerickson/Kern/issues/20) asks whether Kern’s experimental U1 keys reproduce the first two compact signatures of the [R1 executable draft](https://github.com/SHRINCS/shrincs-bip/blob/4a01ad55578d83931ffa4b29f6a8931691725a12/impl/shrincs.py#L1744-L1882). The examples are public. Never use these keys for funds.

## Public answers

Use the 48 consecutive bytes `a0` through `cf` as the seed, tree shape 0 and depth 1. Each counter is bound to one fixed 32-byte message. All byte ranges in this table include both endpoints. Context is the empty byte string. The PRF is deterministic.

| State counter | Digest bytes | Leaf index | Grinding counter | Signature SHA-256 |
| --- | --- | --- | --- | --- |
| 0 | `00`–`1f` | 1 | 19 | `b9328819e652d791c63a92953eb0e2228ddf05384ab4c45c1361fa85d9aac83d` |
| 1 | `20`–`3f` | 0 | 68 | `f7bd393874d1d28d7d0e62b12dd15b8fc9f82a67d592bbc34b5dba35d09b9f1e` |

The 548-byte result consists of the height byte `fe`, 16 bytes of R, one leaf index byte, the two-byte big-endian grinding counter, 32 chain values of 16 bytes each and a 16-byte sibling hash. No transaction hash type is appended. Both leaves sit at height 254. The grinding counter encodes the first acceptable digit sum for a single digest. It conveys no information about which leaf is safe to use next.

Run `python3 -BS tests/reference.py /path/to/impl/shrincs.py` in isolation to regenerate these answers. [The reference check](tests/reference.py) verifies the SHA-256 of the pinned source bytes before executing them.

## Host-only contract

The [header](u1.h) rejects builds defining `ESP_PLATFORM`. The [implementation](u1.c) links against Kern’s lab crypto source list. All new build instructions live under this directory. Pass nonoverlapping buffers of exactly the declared sizes and check the integer return code. A failure returns -1 and clears any supplied 548-byte output.

1. Only state counters 0 and 1 are accepted. For counter 2 the draft selects the stateless path. This narrow API rejects the call so that the caller must decide what to do with an exhausted key.
2. The fixed vector accepts only its prescribed message for each leaf. A second test namespace reserves `d0` through `df` in the 16-byte SK.prf slot, offsets 16–31. Integration tests must generate fresh public SK.seed and PK.seed bytes on each run. Changing SK.prf alone leaves the one-time keys unchanged, so the fixed pair of seeds cannot enter that second namespace.
3. The fixture regenerates both roots with `lab_keygen` and checks the complete key before signing. That cost is intentional. A corrupt stateless root could otherwise alter the message bound to a valid one-time key. A malformed shape, depth or root is rejected before any chain value is emitted.
4. The caller must reserve the state counter before invoking the primitive. This function has no memory of earlier calls, cannot establish freshness, and cannot prevent leaf reuse by a caller in the dynamic namespace. The marker only identifies test data. Never link this function to a real signer.

## Reproduce the cross-check

Use the repository root, an isolated build image containing CMake 3.20+, a C11 and C++20 toolchain and Python 3.12. The run below uses the local simulator image. Set `R1` to the absolute filename of [impl/shrincs.py](https://github.com/SHRINCS/shrincs-bip/blob/4a01ad55578d83931ffa4b29f6a8931691725a12/impl/shrincs.py). Set `NODE_SRC` to the absolute path of [bitcoin-dev’s src directory](https://github.com/shrincsnet/bitcoin-dev/tree/52785a92f5cbfa7af4be66354b151d7717b0b38f/src). Only the seven files listed in [node.sha256](tests/node.sha256) are needed. Keep the external inputs read-only and review them before running.

```sh
set -eu
test -f "$R1"
test -d "$NODE_SRC"
docker run --rm --network none --read-only --cap-drop ALL \
  --security-opt no-new-privileges --user 65534:65534 \
  --tmpfs /tmp:rw,exec,nosuid,mode=1777,size=256m \
  -v "$PWD/lab/crypto:/work/lab/crypto:ro" \
  -v "$PWD/lab/stateful/primitive:/work/lab/stateful/primitive:ro" \
  -v "$PWD/main/utils/secure_mem.h:/work/main/utils/secure_mem.h:ro" \
  -v "$R1:/ref/r1.py:ro" -v "$NODE_SRC:/ref/src:ro" \
  -w /work/lab/stateful/primitive --entrypoint /bin/bash kern-lab-sim:local \
  -euo pipefail -c '
    flags="-O2"
    cmake -S tests -B /tmp/u1 -DR1=/ref/r1.py -DNODE_SRC=/ref/src \
      -DCMAKE_C_FLAGS="$flags" -DCMAKE_CXX_FLAGS="$flags"
    cmake --build /tmp/u1 -j4
    ctest --test-dir /tmp/u1 -V
  '
```

For the sanitizer pass replace `-O2` with `-O1 -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all`.

## Results and boundaries

On 2026-12-12 both builds passed using GCC and G++ 13.3.0 with Python 3.12.3 on Linux. We compared all eight external files with their pinned GitHub versions. Changing a single source file in a temporary copy separately confirmed the R1 and node hash checks stop the corresponding test.

- The [fixture](tests/fixture.c) supplied the same 48-byte public key and all 1,096 signature bytes as R1. The runner checked the `ESP_PLATFORM` refusal. Invalid pointers, altered shape, depth, SK.prf, either root, mismatched fixed digest, unauthorized patterns and counters 2 and UINT_MAX failed. Rejections with an output buffer cleared it.
- The [R1 check](tests/check.py) and [node check](tests/node.cpp) each verified both signatures. Both rejected 15 independent changes per signature. These cover a one-byte zero context, truncation, a changed digest, one byte in each public key component and nine signature positions covering the height, R, index, both grinding bytes, chain data and authentication path.
- An additional isolated run compared both leaves of a fresh, disposable marked key against R1 through a temporary C shared library. The committed fixture intentionally keeps the two fixed reproducible examples. The dynamic integration still needs separate reservation and recovery tests.

The node check compiles the unmodified [signature verifier](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/src/crypto/shrincs.cpp#L296-L391) and portable SHA-256. No node daemon, script interpreter, transaction policy, P4 hardware or storage is exercised. There is no self-verification step inside the fixture. The harness performs independent checks after signing. Grinding exhaustion was not induced. No fault resistance, constant-time behavior or durable counter safety is claimed. Track the storage requirement separately in [#19](https://github.com/billerickson/Kern/issues/19).

## Provenance and licensing

This host fixture and its tests use the [repository MIT license](../../../LICENSE). They link the existing [lab implementation](../../crypto/PROVENANCE.md), including its [third-party notices](../../crypto/NOTICE.txt). The C code implements the R1 [stateful hash inputs](https://github.com/SHRINCS/shrincs-bip/blob/4a01ad55578d83931ffa4b29f6a8931691725a12/impl/shrincs.py#L535-L608) and [WOTS+C algorithms](https://github.com/SHRINCS/shrincs-bip/blob/4a01ad55578d83931ffa4b29f6a8931691725a12/impl/shrincs.py#L825-L959) using the same portable SHA-256 as Kern’s lab. The reference Python and [MIT-licensed node sources](https://github.com/shrincsnet/bitcoin-dev/blob/52785a92f5cbfa7af4be66354b151d7717b0b38f/COPYING) remain external test inputs.
