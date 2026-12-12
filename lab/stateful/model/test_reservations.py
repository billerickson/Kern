"""Only public identifiers and counters. These callbacks never sign data."""

from copy import copy, deepcopy
from hashlib import shake_256
from itertools import count
import pickle
from threading import Event, Thread
import unittest

from reservations import Busy, Session, SimNVS, StatelessRequired


_ids = count()


def public_id():
    # Distinct opaque identifiers. No claim of actual key generation.
    return shake_256(str(next(_ids)).encode()).digest(48)


class SessionTests(unittest.TestCase):
    def test_reserved_before_callback_then_exhausted(self):
        pk, store = public_id(), SimNVS()
        session = Session.fresh(pk, store=store)
        prefix = b"K11-U1/" + pk
        self.assertEqual(store.read(), prefix + b"\x00")

        def observe(counter):
            self.assertIsNone(store.pending)
            self.assertEqual(store.read(), prefix + (b"\x01" if counter == 0 else b"X"))
            return str(counter)

        self.assertEqual(session.sign(observe), "0")
        self.assertEqual(session.sign(observe), "1")
        with self.assertRaises(StatelessRequired):
            session.sign(self.fail)
        self.assertEqual(store.read(), prefix + b"X")

    def test_fresh_is_not_resume(self):
        pk, store = public_id(), SimNVS()
        session = Session.fresh(pk, store=store)
        session.close()
        with self.assertRaises(StatelessRequired):
            session.sign(self.fail)
        with self.assertRaises(StatelessRequired):
            Session.fresh(pk)  # even with an empty slot
        saved = store.read()
        with self.assertRaises(StatelessRequired):
            Session.fresh(public_id(), store=store)
        self.assertEqual(store.read(), saved)

    def test_public_key_and_no_copy(self):
        pk = public_id()
        for value in (pk[:-1], pk + b"!", bytearray(pk), None):
            with self.assertRaises(ValueError):
                Session.fresh(value)
        session = Session.fresh(pk)
        for duplicate in (copy, deepcopy, pickle.dumps):
            with self.assertRaises(TypeError):
                duplicate(session)

    def test_callback_exception_retires(self):
        store = SimNVS()
        session = Session.fresh(public_id(), store=store)
        calls = []

        def lost_reply(counter):
            calls.append(counter)
            raise TimeoutError

        with self.assertRaises(TimeoutError):
            session.sign(lost_reply)
        self.assertEqual(calls, [0])
        self.assertEqual(store.read()[-1:], b"\x01")
        with self.assertRaises(StatelessRequired):
            session.sign(self.fail)

    def test_reentry_and_second_thread_do_not_reserve(self):
        session = Session.fresh(public_id())
        entered, release = Event(), Event()
        calls = []

        def wait(counter):
            with self.assertRaises(Busy):
                session.sign(self.fail)
            entered.set()
            self.assertTrue(release.wait(timeout=5))
            calls.append(counter)

        worker = Thread(target=session.sign, args=(wait,))
        worker.start()
        try:
            self.assertTrue(entered.wait(timeout=5))
            with self.assertRaises(Busy):
                session.sign(self.fail)
            with self.assertRaises(Busy):
                session.close()
        finally:
            release.set()
            worker.join(timeout=5)
        self.assertFalse(worker.is_alive())
        session.sign(calls.append)
        self.assertEqual(calls, [0, 1])


if __name__ == "__main__":
    unittest.main()
