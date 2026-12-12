"""Counterexamples only. No signing callback ever performs cryptography."""

from pathlib import Path
import subprocess
import sys
import unittest

from reservations import Session, SimNVS, StatelessRequired
from test_reservations import public_id


def naive_next(image, pk, genuine):
    """An intentionally insufficient design that trusts any authentic image."""
    # Give this design a perfect integrity check. The oracle knows every
    # record this signer actually committed, but has no ordering information.
    if image not in genuine or image[:-1] != b"K11-U1/" + pk:
        raise ValueError("not a genuine record for this public key")
    return {b"\x00": 0, b"\x01": 1, b"X": None}[image[-1:]]


class RollbackTests(unittest.TestCase):
    def test_authentic_history_cannot_prove_freshness(self):
        pk, store = public_id(), SimNVS()
        session = Session.fresh(pk, store=store)
        original = store.read()
        issued = session.sign(int)  # counter only
        current = store.read()
        genuine = {original, current}
        with self.assertRaises(ValueError):
            naive_next(original[:-1] + b"X", pk, genuine)

        # After rollback a naive reboot would select 0 again.
        self.assertEqual(naive_next(current, pk, genuine), 1)
        store.committed = original
        self.assertEqual((issued, naive_next(store.read(), pk, genuine)), (0, 0))
        # The live session knows the next counter should be 1. Once it
        # notices the mismatch even replacing the correct record cannot help.
        with self.assertRaises(StatelessRequired):
            session.sign(self.fail)
        store.committed = current
        with self.assertRaises(StatelessRequired):
            session.sign(self.fail)

    def test_identical_clones_choose_the_same_counter(self):
        pk, first, second = public_id(), SimNVS(), SimNVS()
        session = Session.fresh(pk, store=first)
        session.sign(int)
        genuine = {first.read()}
        second.committed = first.read()
        # Independent readers of the same genuine image both propose 1.
        choices = [naive_next(s.read(), pk, genuine) for s in (first, second)]
        self.assertEqual(choices, [1, 1])
        # Having two copies of the slot cannot create a second live owner.
        with self.assertRaises(StatelessRequired):
            Session.fresh(pk, store=second)
        self.assertEqual(session.sign(int), 1)
        genuine.add(first.read())
        self.assertIsNone(naive_next(first.read(), pk, genuine))
        self.assertEqual(naive_next(second.read(), pk, genuine), 1)

    def test_valid_foreign_records_bind_every_key_byte(self):
        for index in range(48):
            with self.subTest(index=index):
                pk, store = public_id(), SimNVS()
                other = bytearray(pk)
                other[index] ^= 1
                foreign = SimNVS()
                Session.fresh(bytes(other), store=foreign).close()
                session = Session.fresh(pk, store=store)
                store.committed = foreign.read()
                with self.assertRaises(StatelessRequired):
                    session.sign(self.fail)

    def test_erased_torn_and_out_of_range_records(self):
        for fault in ("erase", "truncate", "extra", "range", "ahead"):
            with self.subTest(fault=fault):
                store = SimNVS()
                session = Session.fresh(public_id(), store=store)
                initial = store.read()
                store.committed = {
                    "erase": None,
                    "truncate": initial[:-1],
                    "extra": initial + b"\x01",
                    "range": initial[:-1] + b"\x02",
                    "ahead": initial[:-1] + b"\x01",
                }[fault]
                with self.assertRaises(StatelessRequired):
                    session.sign(self.fail)
                store.committed = initial
                with self.assertRaises(StatelessRequired):
                    session.sign(self.fail)

    def test_fresh_interpreter_cannot_resume_from_slot(self):
        # A new process does not share the volatile public-key guard.
        pk, store = public_id(), SimNVS()
        session = Session.fresh(pk, store=store)
        for marker in (0, 1, None):
            with self.subTest(next_counter=marker):
                subprocess.run(
                    [sys.executable, "-c", """
import sys
from reservations import Session, SimNVS, StatelessRequired
pk, slot = sys.stdin.buffer.read(48), SimNVS()
slot.committed = sys.stdin.buffer.read()
try:
    Session.fresh(pk, store=slot)
except StatelessRequired:
    sys.exit(0)
sys.exit("resumed an existing record")
"""],
                    cwd=Path(__file__).resolve().parent,
                    input=pk + store.read(),
                    check=True,
                )
                if marker is not None:
                    self.assertEqual(session.sign(int), marker)


if __name__ == "__main__":
    unittest.main()
