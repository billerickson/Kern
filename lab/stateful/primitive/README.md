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
