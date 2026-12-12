# What belongs in a Kern port?

The experiment asks the smallest question we could validate with a node. Can a user approve a real spend without trusting the host to choose its digest? The [login lab](https://github.com/billerickson/Kern/pull/11) keeps the answer independent of existing wallet keys. It does not import the normal PSBT flow.

## Three independent boundaries

**Primitive.** [Lab 0.2 uses U1](identity.html). The [portable C signer](https://github.com/billerickson/Kern/pull/9) derives an 82-byte secret key and 48-byte public key from 48 bytes supplied by Kern’s random generator. The 48 public bytes are the public seed, stateless root and stateful root. The stateless path still binds the final root. Dropping it changes the message. A fresh 16-byte randomizer is mandatory. A signature begins with ff and occupies 5,777 bytes before transaction framing.

**Wallet policy.** The [codec](https://github.com/billerickson/Kern/pull/10) fixes the Delving script, commits to a sibling that fails and constructs the full signature message. Only one input, one output, version 2, sequence `fffffffd` as an integer, locktime zero and ALL are possible. No alternative spend branch can be imported. The [historical fixture](network.html) uses a different sibling, so it needs a test-only adapter. The [regtest run](replay.html) exercises the actual lab policy.

**Review and transport.** A fresh key lasts for one lab session. No backup, change, xpub or general derivation is implied. The UI keeps only the approved request snapshot. A worker performs the long computations. Exports refuse occupied names and compare a readback. Retry after a write failure reuses the same signed bytes. An SD readback is evidence of a successful immediate read. It cannot establish durability across a sudden power loss.

## The 120-byte request

This private lab format has no PSBT compatibility. The [host](https://github.com/billerickson/Kern/blob/d37edea4dbfe1cae211245f48e2c65e5c8d7d6f7/lab/coordinator.py) and [device](https://github.com/billerickson/Kern/blob/d37edea4dbfe1cae211245f48e2c65e5c8d7d6f7/lab/lab_io.c) implement the following contract. Integers are little-endian.

| Offset | Bytes | Meaning |
| --- | --- | --- |
| 0 | 4 | ASCII KSN1, a format marker only |
| 4 | 32 | Nonzero funding txid in display byte order |
| 36 | 4 | Output index below 0xffffffff |
| 40 | 8 | Claimed input value up to 2,100,000,000,000,000 sats |
| 48 | 8 | Absolute fee from 1 to 100,000 sats, leaving at least 330 |
| 56 | 32 | Input witness program, required to match the session key |
| 88 | 32 | Nonzero destination witness program |

The amount and fee bounds are local experiment limits. They do not predict node policy. A malicious host can propose a false amount, an unrelated outpoint or its own destination. The signer commits to the exact script and amount, but it has no chain data. A wrong amount should invalidate a spend against the real prevout. A wrong destination can still be authorized if a user approves it. Check both independently. The network has no unique signature-domain identifier. Neither this frame nor a `tb1z` address provides replay protection.

## What should be reused?

Review the [source ledger and licensing](https://github.com/billerickson/Kern/blob/d37edea4dbfe1cae211245f48e2c65e5c8d7d6f7/lab/crypto/PROVENANCE.md) before adopting any imported file. Start with the [known-answer tests](https://github.com/billerickson/Kern/tree/d37edea4dbfe1cae211245f48e2c65e5c8d7d6f7/lab/crypto/tests), the [transaction fixtures](https://github.com/billerickson/Kern/tree/d37edea4dbfe1cae211245f48e2c65e5c8d7d6f7/lab/tx/test) and the [card-swap regression](https://github.com/billerickson/Kern/pull/13). Keep independent verification before optimizing. The wrapper clears selected secrets. Neither complete erasure nor side-channel resistance has been demonstrated.

A production path would still need an agreed derivation and restore protocol, descriptor commitments, fee and change validation, supported PSBT fields and recovery tests. A lost signing reply says nothing about whether a stateful leaf has been consumed. Before considering that path, demonstrate how restoring an old backup, cloning a card or cutting power cannot reuse a one-time key. See the [draft state guidance](https://github.com/SHRINCS/shrincs-bip/blob/5a6878a03bb9e7be713b310f3d7ca31d8a05ec14/docs/state.md).
