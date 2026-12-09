"""Centralized, namespaced per-user UzeNet preferences.

The file format and locking rules match uzenet-preferences.c.  This module is
intended for Python services such as uzenet-api; C services should use the
shared C implementation.
"""
from __future__ import annotations

from contextlib import contextmanager
import fcntl
import os
from pathlib import Path
import re
import tempfile
from typing import Dict, Iterable, Mapping, Optional

HEADER = "UZENET-PREFERENCES\t1\n"
KEY_MAX = 63
VALUE_MAX = 255
ENTRY_MAX = 256
FILE_MAX = 64 * 1024
_KEY_RE = re.compile(r"^[a-z][a-z0-9_-]*(?:\.[a-z0-9_-]+)+$")


def validate_key(key: str) -> None:
    if not isinstance(key, str) or len(key) > KEY_MAX or not _KEY_RE.fullmatch(key):
        raise ValueError(f"invalid preference key: {key!r}")


def validate_value(value: str) -> None:
    if not isinstance(value, str) or len(value.encode("utf-8")) > VALUE_MAX:
        raise ValueError("preference value is not text or is too long")
    if any(ord(char) < 0x20 or char in "\t\r\n" for char in value):
        raise ValueError("preference value contains a control character")


class PreferenceStore:
    def __init__(self, root: os.PathLike[str] | str = "/var/lib/uzenet/preferences") -> None:
        self.root = Path(root)

    def _paths(self, uid: int) -> tuple[Path, Path]:
        if not isinstance(uid, int) or not 0 <= uid <= 65535:
            raise ValueError("UID must be 0..65535")
        return self.root / f"{uid:05d}.prefs", self.root / f".{uid:05d}.lock"

    @contextmanager
    def _lock(self, uid: int, exclusive: bool, create_root: bool = False):
        path, lock_path = self._paths(uid)
        if create_root:
            self.root.mkdir(mode=0o770, parents=True, exist_ok=True)
        elif not self.root.exists():
            yield path
            return
        lock_fd = os.open(lock_path, os.O_RDWR | os.O_CREAT, 0o660)
        try:
            fcntl.flock(lock_fd, fcntl.LOCK_EX if exclusive else fcntl.LOCK_SH)
            yield path
        finally:
            fcntl.flock(lock_fd, fcntl.LOCK_UN)
            os.close(lock_fd)

    @staticmethod
    def _read_unlocked(path: Path) -> Dict[str, str]:
        try:
            if path.stat().st_size > FILE_MAX:
                raise ValueError("preference file is too large")
            text = path.read_text(encoding="utf-8")
        except FileNotFoundError:
            return {}
        lines = text.splitlines()
        if not lines or lines[0] != HEADER.rstrip("\n"):
            raise ValueError("invalid UzeNet preference header")
        result: Dict[str, str] = {}
        for line in lines[1:]:
            if not line or line.startswith("#"):
                continue
            try:
                key, value = line.split("\t", 1)
            except ValueError as error:
                raise ValueError("malformed preference line") from error
            validate_key(key)
            validate_value(value)
            result[key] = value
        if len(result) > ENTRY_MAX:
            raise ValueError("too many preference entries")
        return result

    def load(self, uid: int) -> Dict[str, str]:
        with self._lock(uid, exclusive=False) as path:
            if not self.root.exists():
                return {}
            return self._read_unlocked(path)

    def get(self, uid: int, key: str, default: Optional[str] = None) -> Optional[str]:
        validate_key(key)
        return self.load(uid).get(key, default)

    @staticmethod
    def _write_unlocked(root: Path, path: Path, preferences: Mapping[str, str]) -> None:
        if len(preferences) > ENTRY_MAX:
            raise ValueError("too many preference entries")
        for key, value in preferences.items():
            validate_key(key)
            validate_value(value)
        fd, temporary_name = tempfile.mkstemp(prefix=path.name + ".tmp.", dir=root)
        temporary = Path(temporary_name)
        try:
            with os.fdopen(fd, "w", encoding="utf-8", newline="\n") as handle:
                handle.write(HEADER)
                for key in sorted(preferences):
                    handle.write(f"{key}\t{preferences[key]}\n")
                handle.flush()
                os.fsync(handle.fileno())
            os.chmod(temporary, 0o660)
            os.replace(temporary, path)
            directory_fd = os.open(root, os.O_RDONLY | getattr(os, "O_DIRECTORY", 0))
            try:
                os.fsync(directory_fd)
            finally:
                os.close(directory_fd)
        finally:
            try:
                temporary.unlink()
            except FileNotFoundError:
                pass

    def update(
        self,
        uid: int,
        changes: Mapping[str, str] | None = None,
        remove: Iterable[str] = (),
    ) -> Dict[str, str]:
        changes = changes or {}
        for key, value in changes.items():
            validate_key(key)
            validate_value(value)
        remove_keys = tuple(remove)
        for key in remove_keys:
            validate_key(key)
        with self._lock(uid, exclusive=True, create_root=True) as path:
            preferences = self._read_unlocked(path)
            preferences.update(changes)
            for key in remove_keys:
                preferences.pop(key, None)
            self._write_unlocked(self.root, path, preferences)
            return dict(preferences)

    def set(self, uid: int, key: str, value: str) -> None:
        self.update(uid, {key: value})

    def delete(self, uid: int, key: str) -> None:
        self.update(uid, remove=(key,))

    def namespace(self, uid: int, name: str) -> Dict[str, str]:
        if not re.fullmatch(r"[a-z][a-z0-9_-]*", name):
            raise ValueError("invalid namespace")
        prefix = name + "."
        return {key: value for key, value in self.load(uid).items()
                if key.startswith(prefix)}
