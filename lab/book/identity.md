# Verification can outlive a signing rule

**K04 and K10 · 12 December 2026 · [Issue 15](https://github.com/billerickson/Kern/issues/15)**

Lab 0.1 used a depth-zero unbalanced FXMSS tree (U0). Lab 0.2 generates U1, the smallest unbalanced tree allowed by the R1 draft. Both runs sign statelessly. The independent question behind this change was whether a verifier accepting the old example implies that a current signer may generate it. We found that implication false.

## Which operation changed?

| Operation on the two fixed examples | U0 / 0000 | U1 / 0001 |
| --- | --- | --- |
| Older draft f6ec72b generates and signs | Yes | Yes |
| Python R1 generates and signs | InvalidFxmssStructure | Yes |
| Python R1 verifies the stateless signature | Yes | Yes |
| C++ node 52785a9 verifies the stateless signature | Yes | Yes |
| Kern lab 0.2 generates and signs | Host regression only | Device and simulator build target |

The [draft rule](https://github.com/SHRINCS/shrincs-bip/blob/4a01ad55578d83931ffa4b29f6a8931691725a12/SHRINCS.md#L2311-L2317), [R1 generator](https://github.com/SHRINCS/shrincs-bip/blob/4a01ad55578d83931ffa4b29f6a8931691725a12/impl/shrincs.py#L1712-L1731) and [signing checks](https://github.com/SHRINCS/shrincs-bip/blob/4a01ad55578d83931ffa4b29f6a8931691725a12/impl/shrincs.py#L1840-L1863) agree. The signer checks structure before choosing stateless mode. A stateless verifier gets a 48-byte public key containing two roots and a public seed. It never sees those two structure bytes. [TVS-000001](https://github.com/shrincsnet/shrincs.review/blob/48cab97ab84d522ad1c7142fc3164a7251c9f48d/crosstest/vectors/TVS-000001.md#L123-L130) already documents the version change.

**Two different trees are involved.** FXMSS depth changes how the final 16 public-key bytes are derived. The [P2MR script tree](port.html) remains at depth one in both releases. Its sibling is the hash of an OP_RETURN leaf. A third, separate choice is the signing path. We supply no state counter and emit a stateless signature beginning with ff.

## K04 · Compare the bytes

Use the public seed bytes 00 through 2f, first 32 bytes as the message, first 16 as explicit randomness, empty context and no counter. Never reuse this pattern for an actual wallet. The first 32 bytes of both public keys are `202122232425262728292a2b2c2d2e2f017bd5a63a0ec4689a6e7ab02a58182b`.

| Checkpoint | U0 | U1 |
| --- | --- | --- |
| Stateful root | `5e9f327b1a1f0911749bd72e9c504663` | `1bdea1fee29ab53b1d9f6448969a9750` |
| SHA-256 of 5,777 signature bytes | `1cab8bfc6b0448d0822b36029dec8c595e5d2034fb43cd79b28164520ee4df68` | `159cca7b5b401a94a473b64896b8169acc9f6595923e182f1787467b9e7daa79` |
| Lab P2MR witness program | `994d45c9b2632c9a7aa06dad24fd3a6f0f4da70193b7b6e333ff5511f7016b65` | `8d2c03d75c5df49442e7a2f6206e98281491d8c128545d724230b6bbf3ca59b4` |

The earlier port computed one WOTS+C public key at height 255. The [U1 implementation](https://github.com/billerickson/Kern/blob/d37edea4dbfe1cae211245f48e2c65e5c8d7d6f7/lab/crypto/lab_crypto.c) computes leaves 0 and 1 at height 254. It encodes depth in the WOTS+C secret derivation address and hashes the ordered children at height 255, index 0, with address type 18. The stateful root prefixes the stateless message. This changes the signature randomizer, FORS and all five XMSS components even with the same external randomness.

[Exact answers](https://github.com/billerickson/Kern/blob/d37edea4dbfe1cae211245f48e2c65e5c8d7d6f7/lab/crypto/tests/kern.csv) and [22 checkpoints](https://github.com/billerickson/Kern/blob/d37edea4dbfe1cae211245f48e2c65e5c8d7d6f7/lab/crypto/tests/checkpoints.csv) are the Kern-specific subset of an independent interoperability study. Ranges are zero-based and end-exclusive. The three public-key slices use key offsets. Signature offsets include the indicator. The independently reported [Rust implementation](https://github.com/shrincsnet/bdk-dev/blob/88a2202a87c4cce92db474c5c0c4997ada2d4cab/crates/shrincs/src/lib.rs) regenerated both examples, and [node d8b7845](https://github.com/shrincsnet/bitcoin-dev/blob/d8b78453361927175ce9c3c4465bd9294659f26a/src/crypto/shrincs.h) verified both. We did not rerun that Rust study.

We separately built the Kern C examples, matched all 22 checkpoints and compared all signature bytes with the [older Python reference](https://github.com/SHRINCS/shrincs-bip/blob/f6ec72bce4835a4b881a759c464c34c1aeb6d7a8/impl/shrincs.py). The U1 signature matched R1 Python byte for byte. R1 verified both examples and returned its structure error for U0 generation and signing. A separate build of the 52785a9 node verifier accepted both and rejected altered message, context and signature. These results cover specific examples and draft pins.

```bash
cmake -S lab/crypto/tests -B build-crypto -DCMAKE_C_FLAGS="-O2"
cmake --build build-crypto
ctest --test-dir build-crypto -V --no-tests=error
```

Both tests also passed with AddressSanitizer and UndefinedBehaviorSanitizer. The original [kat.c](https://github.com/billerickson/Kern/blob/248a7e381d324458f6cfd286ad74ffe4ecf6f357/lab/crypto/tests/kat.c) remains byte-identical. The new signer rejects both the U0 secret and a U0 root relabelled as U1. It recomputes the stateful root before signing. Additional hashing has a device cost still to measure in [issue 5](https://github.com/billerickson/Kern/issues/5).

## K10 · Recovery and review

**U1 is a new identity.** Changing the structure changes the public key, leaf, witness program and address. The U1 signer cannot spend an old U0 output just by changing metadata. A future recoverable wallet must preserve the draft and derivation rules, tree shape and depth, complete public key and script policy, including the sibling. Reconstruct the address against a known reference before accepting a restore. A stateful wallet would additionally require safe counter recovery. The disposable lab deliberately offers no restore, no seed export and no migration.

For a follow-up, try restoring identical test entropy under two profiles. Require an explicit mismatch before exposing a receive address whenever the full key or script commitment differs. Keep verification, signing eligibility, recovery and node acceptance separate in any review. No upstream submission is implied.
