# Stateless SHRINCS primitive

[Issue #1](https://github.com/billerickson/Kern/issues/1) asks whether a portable subset of the SeedSigner prototype can reproduce the draft’s answers inside Kern. The host test checks that question with disposable data. [Provenance](PROVENANCE.md) records what we retained, changed and excluded.

## Contract

The only interface for application code is [lab_crypto.h](lab_crypto.h). The implementation signs a 32-byte digest with empty context. Its caller constructs the P2MR sighash and validates the transaction. A signature starts with `ff` and occupies 5,777 bytes. When using SIGHASH_ALL the transaction layer appends `01` to that result. Reject any unexpected buffer length before calling these fixed-size C functions.

- Generate the 48-byte seed and 16-byte signing randomizer with a trusted source. Abort on RNG failure. Never use the test inputs below for funds. A non-null pointer alone cannot establish entropy.
- Treat the 82-byte secret key as opaque and trusted. The self-check catches some faults, including a corrupted stateless root in the test. It cannot authenticate an arbitrary secret key or guarantee fault resistance. Compare the public key and reconstructed script to the intended prevout independently.
- Use fresh, disposable keys on SHRINCSnet only. Erase caller-owned secrets on success, cancellation and failure. The API has no persistent signing counter, key transport, seed recovery or network selection.
- Include [sources.cmake](sources.cmake) only in a lab build. Firmware uses Kern’s existing secure_memory component. This path uses software SHA-256 in a single calling task. No SHA peripheral, dynamic allocations or progress callbacks are required.

## Repeat the host check

From the repository root, use a clean build directory. Review the code and run it in an isolated environment.

```sh
set -eu
cmake -S lab/crypto/tests -B build-crypto -DCMAKE_C_FLAGS="-O2 -fstack-usage"
cmake --build build-crypto
ctest --test-dir build-crypto --output-on-failure
```

For additional runtime checks, use another build directory and set C flags to `-O1 -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer`. The test uses explicit failure exits even in release builds.

The [test](tests/kat.c) checks the exact serialized keys and SHA-256 of the complete signature, verifies the signature, flips one byte at a time and verifies again after restoring the original. Negative cases cover the digest, stateful root, signature indicator, signature randomizer, FORS, first and last hypertree bytes, absent signing randomness, unsupported depth and an inconsistent secret key. The last three cases require all 5,777 output bytes to be zero.

## R1 companion and version boundaries

Firmware since lab 0.2 targets [R1](https://github.com/SHRINCS/shrincs-bip/blob/4a01ad55578d83931ffa4b29f6a8931691725a12/impl/shrincs.py#L1712-L1731) with structure 0001 (unbalanced, depth one). No state counter is used. U0 remains in host-only regressions for the older draft. Verification can accept a U0 example even though R1 prohibits its generation and signing. See [K04 and K10](../book/identity.md) for the complete comparison and recovery implications.

The second CTest uses Python 3 to compare both public keys, signature hashes and 22 component hashes in tests/kern.csv and tests/checkpoints.csv. For cross-checks, vector0 and vector1 each write 48 public key bytes followed by 5,777 signature bytes on stdout. Both use the public pattern below. Run the Python example against R1 with structure bytes([0, 1]) for U1. Check the returned key and signature against vector1. Supplying bytes([0, 0]) to R1 keygen should return Err(InvalidFxmssStructure()).

## Historical U0 answers

Generated with [SHRINCS draft f6ec72b](https://github.com/SHRINCS/shrincs-bip/blob/f6ec72bce4835a4b881a759c464c34c1aeb6d7a8/impl/shrincs.py#L1610-L1651), SHA-256 `b633a58f63d1799f6494209c64a6dea17445df847543540f632dffcf97d7d3dc` for the Python file. This is the draft cited by the prototype. Use an isolated checkout of that revision to reproduce the following public example.

```python
from hashlib import sha256
from impl.shrincs import shrincs_keygen, shrincs_sign, shrincs_verify
sk, pk = shrincs_keygen(bytes(range(48)), b'\x00\x00')
msg = bytes(range(32))
sig = shrincs_sign(msg, b'', sk, None, bytes(range(16)))
assert shrincs_verify(msg, sig, b'', pk)
print(pk.hex())
print(len(sig), sha256(sig).hexdigest())
```

```text
202122232425262728292a2b2c2d2e2f017bd5a63a0ec4689a6e7ab02a58182b5e9f327b1a1f0911749bd72e9c504663
5777 1cab8bfc6b0448d0822b36029dec8c595e5d2034fb43cd79b28164520ee4df68
```

## Scope of the result

On 2026-12-12, the host runner passed in separate network-isolated processes with GCC 16.2.1 on x86-64, both optimized and with AddressSanitizer and UndefinedBehaviorSanitizer. At `-O2` the largest individual library frame reported by `-fstack-usage` was 2,592 bytes in `slhi_xmss_node`. Nested calls and caller buffers add to this figure. Keep the signature off the firmware task stack. Measure actual P4 stack high-water marks, watchdog behavior, latency and RNG availability separately. Host checks alone cannot establish transaction validity, device safety, hardware performance or node acceptance.
