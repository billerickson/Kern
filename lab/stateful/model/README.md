# K11 · When may a signer use the next U1 leaf?

[Issue 19](https://github.com/billerickson/Kern/issues/19) · [U1 identity](../../book/identity.md) · [Reservation model](reservations.py) · Host experiment, 12 December 2026

**A committed record can be genuine and stale.** This model admits exactly two counter values for a fresh, disposable key in a single live session. It refuses to resume stateful signing after a reboot. The tests use synthetic public identifiers. No seed, signing key, signature or device storage is needed.

## Run the experiment

From the repository root with Python 3 and the standard library, run

```sh
python3 -m unittest discover -s lab/stateful/model -v
```

A minimal integration can exercise the callback boundary in a fresh interpreter.

```python
from lab.stateful.model.reservations import Busy, Session, StatelessRequired

pk = bytes(range(48))  # Public test identifier only
session = Session.fresh(pk)
for _ in range(3):
    try:
        print(session.sign(lambda counter: f"reserved {counter}"))
    except StatelessRequired:
        print("stateful path unavailable")
    except Busy:
        print("signer already in use")
session.close()
```

The expected sequence is `reserved 0`, `reserved 1`, then `stateful path unavailable`. The third request never enters the callback. `Busy` also refuses entry, including nested requests from the current callback. Avoid launching a second operation while the owner is busy.

`StatelessRequired` rules out this stateful session. A caller with a separately validated key and authorization may deliberately select the stateless path. Recompute the fee and ask for approval again if the transaction changes. A lost reply can mean the previous request succeeded, so reconcile it before considering a replacement. Losing a disposable key on reboot can make both paths unavailable.

## What the model reserves

[R1 counter rules](https://github.com/SHRINCS/shrincs-bip/blob/4a01ad55578d83931ffa4b29f6a8931691725a12/SHRINCS.md#L2976-L2998) and the [store-before-sign guidance](https://github.com/SHRINCS/shrincs-bip/blob/4a01ad55578d83931ffa4b29f6a8931691725a12/docs/state.md#L27-L47) motivate the order. The unbalanced depth-one tree has [two slots](https://github.com/SHRINCS/shrincs-bip/blob/4a01ad55578d83931ffa4b29f6a8931691725a12/SHRINCS.md#L2239-L2241). These counters select one-time leaves. They are separate from the WOTS+C grinding field.

Each simulated record contains ASCII `K11-U1/`, the full 48-byte public key and a one-byte marker. The markers below are hex. `58` means exhausted, the ASCII letter X. This format is private to the experiment.

| Phase | Expected committed slot | Required write, commit and readback | Callback argument |
| --- | --- | --- | --- |
| Create | Absent | `00` | No callback |
| First | `00` | `01` | 0 |
| Last | `01` | `58` | 1 |
| Exhausted or retired | Irrelevant | No write | No callback |

The model compares the entire record, including its key, with the bytes expected from live memory. It marks the session retired **before** attempting the update. Only a successful first callback in the original process and boot permits one more attempt. Exceptions from the callback propagate. Failed storage operations raise `StatelessRequired`. There is no path that returns an unspent reservation to the slot.

For one owner, entry into callback 0 requires a readback of `01`. The exclusive lock spans the callback. Its successful completion can only move the owner to 1. Entry into callback 1 requires readback of `58`, and completion leaves the owner terminal. By induction the observed counter trace is a prefix of `[0, 1]`. A failed update can discard a slot even when no callback ran. This trades availability for avoiding a second use.

## What failed and what passed

| Experiment | Observation |
| --- | --- |
| [Reservation order and concurrency](test_reservations.py) | The first caller owns the signer until the callback returns. Another thread, a nested sign attempt and a competing close see `Busy`. A callback timeout retires the owner. |
| [Power cuts and storage errors](test_power.py) | For creation, first use and final use, inject a power cut or an I/O error before and after read, write, commit and readback. All 48 cases prevent the affected callback. The committed value stays old until commit takes effect. A lost acknowledgment can leave the new value in place. |
| Silent commit loss and reboot | A dropped commit fails readback. Reboots before, during and after each of the two callbacks prevent subsequent stateful use. A callback may already have run when its reply is lost. |
| [Binding and recovery](test_rollback.py) | Replacing a record with a genuine one for a key differing at any of 48 byte positions fails. An erased, truncated, extended, advanced or out-of-range record retires the owner. A fresh interpreter rejects occupied slots in all three states. |

All 13 host tests passed on Python 3.14.10. The simulated storage API stages a complete record, commits it atomically and reads the committed bytes. It can raise `OSError`. A simulated reboot drops pending writes and changes a volatile boot token. The separate malformed-record tests cover selected damaged images. Physical failure modes, write endurance and the guarantees of ESP-IDF NVS remain outside this model.

## Why a genuine record is insufficient

Give a naive recovery policy a perfect integrity oracle. It can tell whether a record for the right public key was genuinely committed at some point. It cannot tell which record is newest.

1. Save the genuine initial image A at counter 0. Commit B at 1 and let the counter-only callback observe 0. Restore A. The naive selector accepts A and proposes 0 again. The live owner expects B and retires.
2. Copy B to another slot. Each naive reader proposes 1. Even after the original advances to exhaustion, B remains genuine. A process-local lock cannot coordinate two independent devices.

The repeated numbers `0,0` and `1,1` are **counter choices only**. These tests create no signatures. A checksum, a valid authentication tag or an exact readback alone cannot distinguish those histories. The model's own bytes have no built-in authentication.

## Scope of the result

- The caller must supply a genuinely new U1 key, generated once, held only for this session and never backed up or cloned. Public bytes cannot establish that history. The model does not verify cryptographic key derivation or enforce which secret a callback uses.
- One loaded module represents one virtual signer. It remembers presented public keys in volatile memory and refuses copying, pickling and use of an inherited session under another process ID. Those checks only prevent local mistakes. A fresh interpreter with erased storage cannot distinguish a falsely declared old key from a newly generated one.
- `Session.close()` is terminal. The model cannot wipe a caller's secret or prevent memory snapshots. With a restored secret, a cloned signer or rollback of the entire execution state, the assumption behind the proof fails. A recoverable design would need independent evidence of freshness and ownership before stateful signing could resume.
- This experiment changes no firmware. It establishes no device durability, rollback resistance or permission to enable stateful signing on an ESP32-P4.
