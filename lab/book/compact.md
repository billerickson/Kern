# Two compact spends, then stateless

**A fresh U1 address worked for all three spends.** On two isolated private chains, the first two transactions each used 255 vB. After exhausting the compact leaves, the third used 1,562 vB. That saves 1,307 vB per compact spend in this transaction shape. The [Lab 0.2 firmware](build.html) remains stateless. This experiment ran only on a Linux host.

## What changed inside the signer?

[U1](identity.html) has two one-time signing leaves. The [K11 session model](https://github.com/billerickson/Kern/pull/26) reserves each one before calling the [K12 signing fixture](https://github.com/billerickson/Kern/pull/27). We checked the committed model record from inside the callback, before generating any signature. No write could remain pending.

| Step | Stored before signing | Leaf used | Result |
| --- | --- | --- | --- |
| Counter 0 | Next counter 1 | 1 | Compact signature |
| Counter 1 | Exhausted | 0 | Compact signature |
| Third compact request | Exhausted | None | Refused before callback |
| Separate stateless request | Exhausted | None | Stateless signature |

The counter counts up while leaf indices count down. Recording exhaustion before using the last leaf avoids treating it as available again. If the signer stops after reservation, it may lose a signing opportunity. That cost is preferable to authorizing the same leaf twice.

**Exhaustion and uncertainty lead to different decisions.** The harness requested a stateless signature only after both earlier transactions were mined and exhaustion was confirmed. In a separate control, removing a model record led to two refusals, zero signing callbacks and no fallback. The experiment has no operation to resume a key after restart.

## What did the node check?

The [test plan](https://github.com/billerickson/Kern/blob/63ce633/lab/stateful/regtest/PLAN.md) required the same witness program throughout each run. Each output funded the next spend. For each transaction, the C digest matched a Python calculation. We changed one bit inside the signature and tested that copy first. In all six pairs the node rejected the changed witness with **Invalid SHRINCS signature**, accepted the original and mined it. Within each pair the txid stayed constant and the witness ID changed.

| Per spend | Compact | Stateless |
| --- | ---: | ---: |
| Signature bytes | 548 | 5,777 |
| Serialized witness stack bytes | 639 | 5,868 |
| Transaction bytes | 735 | 5,964 |
| Weight units | 1,017 | 6,246 |
| Virtual bytes | 255 | 1,562 |
| Fee at 2 test sats/vB | 510 | 3,124 |

Both transactions have 94 stripped bytes. The witness stack adds the item count, three length prefixes, the signature with one hash-type byte, a 51-byte script and a 33-byte control block. Add two bytes for marker and flag. Each stripped byte counts four times toward weight. Rounding weight divided by four up to a whole vB agrees with the node.

The [earlier simulator spend](replay.html) used the same stateless size but a fixed 2,000-sat fee. Here we fixed the rate instead. With one input and one output, the compact fee was 2,614 test sats lower. Each run began with 100,000 test sats and finished with 95,856 at the same program. Other script paths or transaction shapes require their own accounting.

## How to repeat it

Follow the [isolated runner instructions](https://github.com/billerickson/Kern/tree/master/lab/stateful/regtest) for the pinned 52785a9 node with P2MR active at height 1. Compare the [first observations](https://github.com/billerickson/Kern/blob/43d12aa/lab/stateful/regtest/results/first.json) and [clean repeat](https://github.com/billerickson/Kern/blob/43d12aa/lab/stateful/regtest/results/second.json). Each uses fresh disposable inputs. The comparison script rejects a duplicated report. The node runner refuses a mismatched archive.

## Why keep this off the board?

The model records state in memory. The node observes signatures and transactions. Neither can tell a restarted signer whether a prior leaf was already used. Recovering an earlier counter alone would leave that question unanswered. If the next unused leaf is uncertain, stop stateful signing for that key. Keep [durable recovery](https://github.com/billerickson/Kern/issues/19) open separately from [host interoperability](https://github.com/billerickson/Kern/issues/21). No device, storage recovery, public relay or live funds were involved.
