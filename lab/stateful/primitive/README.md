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
