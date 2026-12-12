"""Exercise every boundary of the simulated read, write, commit, read cycle."""

import unittest

from reservations import Session, SimNVS, StatelessRequired
from test_reservations import public_id


class PowerCut(BaseException):
    """The harness can inspect flash after the simulated process disappears."""


class InterruptedStore(SimNVS):
    target = None

    def arm(self, boundary, fault):
        self.trace = []
        self.target = boundary
        self.fault = fault

    def step(self, event):
        if self.target is None:
            return
        self.trace.append(event)
        if len(self.trace) == self.target:
            self.target = None
            if self.fault is PowerCut:
                self.reboot()
            raise self.fault

    def read(self):
        self.step("before read")
        record = super().read()
        self.step("after read")
        return record

    def write(self, record):
        self.step("before write")
        super().write(record)
        self.step("after write")

    def commit(self):
        self.step("before commit")
        super().commit()
        self.step("after commit")


class InterruptionTests(unittest.TestCase):
    def test_storage_boundaries(self):
        events = [
            "before read", "after read", "before write", "after write",
            "before commit", "after commit", "before read", "after read",
        ]
        for phase in ("create", "first", "last"):
            for fault, expected in [(PowerCut, PowerCut), (OSError, StatelessRequired)]:
                for index in range(1, len(events) + 1):
                    with self.subTest(phase=phase, fault=fault, index=index):
                        pk, store = public_id(), InterruptedStore()
                        session = None
                        if phase != "create":
                            session = Session.fresh(pk, store=store)
                            if phase == "last":
                                self.assertEqual(session.sign(int), 0)
                        before = store.read()
                        marker = {"create": b"\x00", "first": b"\x01", "last": b"X"}[phase]
                        after = b"K11-U1/" + pk + marker
                        store.arm(index, fault)
                        with self.assertRaises(expected):
                            if session is None:
                                Session.fresh(pk, store=store)
                            else:
                                session.sign(self.fail)
                        self.assertEqual(store.trace, events[:index])
                        self.assertEqual(store.read(), after if index >= 6 else before)
                        if fault is PowerCut:
                            self.assertIsNone(store.pending)
                        if session is not None:
                            with self.assertRaises(StatelessRequired):
                                session.sign(self.fail)
                        with self.assertRaises(StatelessRequired):
                            Session.fresh(pk)

    def test_commit_silently_dropped(self):
        store = SimNVS()
        session = Session.fresh(public_id(), store=store)
        store.commit = lambda: None
        with self.assertRaises(StatelessRequired):
            session.sign(self.fail)
        self.assertEqual(store.read()[-1:], b"\x00")
        store.commit = lambda: self.fail("cannot retry")
        with self.assertRaises(StatelessRequired):
            session.sign(self.fail)

    def test_reboot_without_an_io_error(self):
        for n in (0, 1):
            for moment in ("before", "during", "after"):
                with self.subTest(counter=n, reboot=moment):
                    pk, store = public_id(), SimNVS()
                    session = Session.fresh(pk, store=store)
                    if n:
                        session.sign(int)
                    calls = []

                    def invoke(counter):
                        calls.append(counter)
                        if moment == "during":
                            store.reboot()
                        return "reply"

                    if moment == "before":
                        store.reboot()
                    if moment == "after":
                        self.assertEqual(session.sign(invoke), "reply")
                        store.reboot()
                    else:
                        with self.assertRaises(StatelessRequired):
                            session.sign(invoke)
                    with self.assertRaises(StatelessRequired):
                        session.sign(self.fail)
                    self.assertEqual(calls, [] if moment == "before" else [n])
                    marker = (b"\x00", b"\x01", b"X")[n + len(calls)]
                    self.assertEqual(store.read(), b"K11-U1/" + pk + marker)


if __name__ == "__main__":
    unittest.main()
