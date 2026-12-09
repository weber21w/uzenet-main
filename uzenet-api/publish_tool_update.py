#!/usr/bin/env python3
"""Publish a reviewed UNTool bundle through the retained official-ROM catalog.

Run as the service user on the server. This command needs no account password
or device pepper: it only calls the administrative ROM publication methods.
"""
import argparse
import hashlib
import os
from pathlib import Path

from account_store import AccountStore
from public_tool_update import FILES, IDS, TOTAL, open_release
from rom_identity import validate_uze_identity


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("image", type=Path)
    p.add_argument("--database", default="/var/lib/uzenet/accounts.db")
    p.add_argument("--rom-dir", type=Path, default=Path("/var/lib/uzenet/roms"))
    p.add_argument("--tool-id", choices=sorted(IDS), default="UNTOOL00")
    p.add_argument("--build", type=int, required=True)
    p.add_argument("--actor", type=int, required=True)
    p.add_argument("--version", default="1.0")
    p.add_argument("--notes", default="Certificate-free official tool updates over verified TLS.")
    args = p.parse_args()
    if not 0 < args.build <= 0xffffffff:
        p.error("build must be a positive uint32")
    data = args.image.read_bytes()
    if len(data) != TOTAL:
        p.error("expected the complete fixed-size UN_TOOL.UZE bundle")
    validate_uze_identity(data, args.tool_id, args.build)
    sha = hashlib.sha256(data).hexdigest()
    name = f"tool-{args.tool_id}-{args.build}-{sha[:16]}.uze"
    filename = FILES[args.tool_id]
    row = (args.build, filename, name, TOTAL, sha)
    # No account operations use this placeholder; credentials never enter the CLI.
    store = AccountStore(args.database, "unused-for-official-rom-publication-only")
    with store.connect() as db:
        if not db.execute("SELECT 1 FROM account_founders WHERE user_id=?", (args.actor,)).fetchone():
            p.error("actor must identify an existing account founder")
    path = args.rom_dir / name
    with path.open("xb") as output:
        os.chmod(path, 0o640)
        output.write(data)
        output.flush()
        os.fsync(output.fileno())
    directory = os.open(args.rom_dir, os.O_RDONLY | os.O_DIRECTORY)
    try:
        os.fsync(directory)
    finally:
        os.close(directory)
    try:
        image, _ = open_release(args.rom_dir, row)
        image.close()
        old = store.get_official_rom_by_room_id(args.tool_id, include_unpublished=True)
        title = "UzeNet Tool" if args.tool_id == "UNTOOL00" else "UzeNet Tool (ESP32-C3)"
        description = "Uzebox WiFi, firmware and UzeNet setup. Updating the tool requires no account."
        if old:
            result = store.update_official_rom(args.actor, old["id"], args.tool_id, args.build,
                title, args.version, description, args.notes, filename, name, TOTAL, sha, "maintenance")
        else:
            result = store.create_official_rom(args.actor, args.tool_id, args.build,
                title, args.version, description, args.notes, filename, name, TOTAL, sha, "maintenance")
    except BaseException:
        path.unlink(missing_ok=True)
        raise
    print(f"Published {args.tool_id} build {result['build']}: {sha}")


if __name__ == "__main__":
    main()
