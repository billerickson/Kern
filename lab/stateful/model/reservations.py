"""Host experiment for a disposable U1 key. No secrets or crypto live here."""

from contextlib import contextmanager
import os
from threading import Lock


class StatelessRequired(RuntimeError):
    """Do not attempt another stateful signature for this session."""


class Busy(RuntimeError):
    """An operation already owns the signer. Do not start a fallback."""


class SimNVS:
    """A single simulated slot. Only committed bytes survive a reboot."""

    def __init__(self):
        self.boot = object()
        self.committed = None
        self.pending = None

    def read(self):
        return self.committed

    def write(self, record):
        self.pending = record

    def commit(self):
        self.committed = self.pending
        self.pending = None

    def reboot(self):
        self.pending = None
        self.boot = object()


# One virtual signer per interpreter. Never clear a public key on close.
_gate = Lock()
_seen = set()


@contextmanager
def _exclusive():
    if not _gate.acquire(blocking=False):
        raise Busy("signer in use")
    try:
        yield
    finally:
        _gate.release()


def _record(pk, counter):
    # The final marker is explicit. No wrap to zero or new leaf after 1.
    return b"K11-U1/" + pk + (b"X" if counter is None else bytes([counter]))


class Session:
    """One live session, with no stateful resume operation."""

    @classmethod
    def fresh(cls, pk, *, store=None):
        """Caller asserts this is a newly generated, never exported U1 key."""
        return cls(pk, SimNVS() if store is None else store)

    def __init__(self, pk, store):
        if type(pk) is not bytes or len(pk) != 48:
            raise ValueError("expected 48 immutable public key bytes")
        with _exclusive():
            if pk in _seen:
                raise StatelessRequired("public key already presented")
            _seen.add(pk)
            self._pk = pk
            self._pid = os.getpid()
            self._store = store
            self._boot = store.boot
            self._next = None
            self._advance(None, _record(pk, 0))
            self._next = 0

    def __reduce_ex__(self, protocol):
        raise TypeError("cannot copy or serialize a live signer")

    def _check_owner(self):
        if self._pid != os.getpid() or self._store.boot is not self._boot:
            raise StatelessRequired("original live session lost")

    def _advance(self, expected, updated):
        self._check_owner()
        try:
            if self._store.read() != expected:
                raise StatelessRequired("missing, stale or foreign state")
            self._store.write(updated)
            self._store.commit()
            if self._store.read() != updated:
                raise StatelessRequired("commit could not be confirmed")
        except OSError as exc:
            raise StatelessRequired("storage outcome unknown") from exc
        self._check_owner()

    def sign(self, callback):
        """Invoke callback(counter) while holding the signer through completion."""
        with _exclusive():
            counter = self._next
            if counter is None:
                raise StatelessRequired("retired or exhausted")
            # Stay retired on any interruption, including a lost callback reply.
            self._next = None
            successor = 1 if counter == 0 else None
            self._advance(_record(self._pk, counter), _record(self._pk, successor))
            result = callback(counter)
            self._check_owner()
            self._next = successor
            return result

    def close(self):
        with _exclusive():
            self._next = None
