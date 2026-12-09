from __future__ import annotations

from dataclasses import dataclass

MAGIC = b"UZROMID1"
MARKER_BYTES = 20


class RomIdentityError(ValueError):
    pass


@dataclass(frozen=True)
class RomIdentity:
    room_rom_id: str
    build: int


def extract_uze_identity(data: bytes) -> RomIdentity | None:
    """Return the one embedded UZROMID1 identity, or None for legacy UZE files."""
    if len(data) < 512:
        return None
    program_size = int.from_bytes(data[8:12], "little")
    end = min(len(data), 512 + program_size)
    payload = data[512:end]
    found: set[tuple[str, int]] = set()
    offset = 0
    while True:
        pos = payload.find(MAGIC, offset)
        if pos < 0:
            break
        if pos + MARKER_BYTES > len(payload):
            raise RomIdentityError("The UZE contains a truncated UzeNet release marker.")
        raw_id = payload[pos + 8:pos + 16]
        build = int.from_bytes(payload[pos + 16:pos + 20], "little")
        try:
            room_rom_id = raw_id.decode("ascii")
        except UnicodeDecodeError as exc:
            raise RomIdentityError("The UZE contains an invalid UzeNet release marker.") from exc
        if any(byte < 0x20 or byte > 0x7E for byte in raw_id) or build < 1:
            raise RomIdentityError("The UZE contains an invalid UzeNet release marker.")
        found.add((room_rom_id, build))
        offset = pos + 1
    if not found:
        return None
    if len(found) != 1:
        raise RomIdentityError("The UZE contains conflicting UzeNet release markers.")
    room_rom_id, build = next(iter(found))
    return RomIdentity(room_rom_id, build)


def validate_uze_identity(data: bytes, room_rom_id: str, build: int) -> bool:
    identity = extract_uze_identity(data)
    if identity is None:
        return False
    if identity.room_rom_id != room_rom_id:
        raise RomIdentityError(
            f"Embedded Room ROM ID {identity.room_rom_id!r} does not match {room_rom_id!r}."
        )
    if identity.build != build:
        raise RomIdentityError(
            f"Embedded ROM build {identity.build} does not match catalog build {build}."
        )
    return True
