"""Shared match replays: CUzeboxEX netplay matches (.cmr files) that players
upload to get a link anyone can watch in the browser emulator.

Each replay is two files in the replay directory: <id>.cmr, the replay as
uploaded, and <id>.json, what the API tells about it. A replay uploaded by
someone signed in stays; others expire after UZENET_REPLAY_TTL_DAYS (90).
The directory holds at most UZENET_REPLAY_MAX_TOTAL_BYTES; when full, new
uploads are refused until replays expire.

Only the header is checked (see documentation/match-replay-format.md in
cuzebox-ex): the emulator that plays a replay checks the rest.
"""
from __future__ import annotations

import json
import os
import secrets
import struct
import time
from pathlib import Path

MAGIC = b"CUEXMRP\0"
HEADER_SIZE = 4544
PLAYERS_MAX = 8
NAME_LEN = 16
ID_ALPHABET = "abcdefghijkmnpqrstuvwxyz23456789"   # no 0/o, 1/l
ID_LEN = 10


class ReplayError(ValueError):
    """The upload is not a match replay we take."""


class ReplayFull(RuntimeError):
    """The replay store is full."""


def _text(raw: bytes) -> str:
    """A zero-padded header string, printable ASCII only."""
    raw = raw.split(b"\0", 1)[0]
    return "".join(chr(c) if 32 <= c < 127 else "?" for c in raw).strip()


def parse_header(blob: bytes) -> dict:
    """What the replay's header says, or ReplayError."""
    if len(blob) <= HEADER_SIZE or blob[:8] != MAGIC:
        raise ReplayError("Not a CUzeboxEX match replay (.cmr).")
    version, header_size = struct.unpack_from("<II", blob, 8)
    if version != 1 or header_size != HEADER_SIZE:
        raise ReplayError("This match replay format is not supported.")
    emu_version = _text(blob[16:48])
    rom_crc, rom_size = struct.unpack_from("<II", blob, 48)
    rom_name = _text(blob[56:120])
    players, played, started = struct.unpack_from("<III", blob, 120)
    if not 1 <= players <= PLAYERS_MAX or not rom_crc or not emu_version:
        raise ReplayError("The match replay's header is damaged.")
    names = [_text(blob[136 + i * NAME_LEN:136 + (i + 1) * NAME_LEN]) for i in range(players)]
    return {
        "emu_version": emu_version,
        "rom_crc": f"{rom_crc:08X}",
        "rom_size": rom_size,
        "rom_name": rom_name,
        "players": names,
        "started_at": started or None,
    }


class ReplayStore:
    def __init__(self, directory: str | Path, max_bytes: int = 4 * 1024 * 1024,
                 max_total_bytes: int = 1024 * 1024 * 1024, ttl_days: int = 90):
        self.directory = Path(directory)
        self.max_bytes = max_bytes
        self.max_total_bytes = max_total_bytes
        self.ttl = ttl_days * 86400

    @staticmethod
    def valid_id(replay_id: str) -> bool:
        return len(replay_id) == ID_LEN and all(c in ID_ALPHABET for c in replay_id)

    def _paths(self, replay_id: str) -> tuple[Path, Path]:
        return self.directory / f"{replay_id}.cmr", self.directory / f"{replay_id}.json"

    def _expired(self, meta: dict, now: float) -> bool:
        expires = meta.get("expires_at")
        return bool(expires) and now >= expires

    def prune(self, now: float | None = None) -> int:
        """Removes expired replays (and half-written ones); returns the bytes still kept."""
        now = time.time() if now is None else now
        kept = 0
        if not self.directory.is_dir():
            return 0
        for meta_path in self.directory.glob("*.json"):
            replay_id = meta_path.stem
            blob_path, _ = self._paths(replay_id)
            try:
                meta = json.loads(meta_path.read_text())
            except (OSError, ValueError):
                meta = None
            if meta is None or self._expired(meta, now) or not blob_path.exists():
                blob_path.unlink(missing_ok=True)
                meta_path.unlink(missing_ok=True)
                continue
            kept += int(meta.get("size", 0))
        for blob_path in self.directory.glob("*.cmr"):
            if not self._paths(blob_path.stem)[1].exists() and now - blob_path.stat().st_mtime > 3600:
                blob_path.unlink(missing_ok=True)
        return kept

    def save(self, blob: bytes, uploader_id: int | None = None, now: float | None = None) -> dict:
        now = time.time() if now is None else now
        if len(blob) > self.max_bytes:
            raise ReplayError(f"A match replay may be at most {self.max_bytes // 1024} KB.")
        info = parse_header(blob)
        self.directory.mkdir(parents=True, exist_ok=True)
        if self.prune(now) + len(blob) > self.max_total_bytes:
            raise ReplayFull("The replay store is full; try again later.")
        for _ in range(16):
            replay_id = "".join(secrets.choice(ID_ALPHABET) for _ in range(ID_LEN))
            blob_path, meta_path = self._paths(replay_id)
            try:
                with open(blob_path, "xb") as handle:
                    handle.write(blob)
            except FileExistsError:
                continue
            meta = dict(info, id=replay_id, size=len(blob), uploaded_at=int(now),
                        expires_at=None if uploader_id else int(now + self.ttl))
            stored = dict(meta, uploader_id=uploader_id)
            tmp = meta_path.with_suffix(".tmp")
            tmp.write_text(json.dumps(stored, separators=(",", ":")))
            os.replace(tmp, meta_path)
            return meta
        raise OSError("Could not choose a replay id")

    def get(self, replay_id: str, now: float | None = None) -> dict | None:
        """The public description of a replay, or None."""
        if not self.valid_id(replay_id):
            return None
        blob_path, meta_path = self._paths(replay_id)
        try:
            meta = json.loads(meta_path.read_text())
        except (OSError, ValueError):
            return None
        if self._expired(meta, time.time() if now is None else now) or not blob_path.exists():
            return None
        meta.pop("uploader_id", None)
        return meta

    def read(self, replay_id: str) -> bytes | None:
        if self.get(replay_id) is None:
            return None
        return self._paths(replay_id)[0].read_bytes()
