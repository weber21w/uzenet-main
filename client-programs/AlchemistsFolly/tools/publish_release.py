#!/usr/bin/env python3
"""Preflight/publish Alchemist's Folly through the UzeNet maintenance API.
Run on uzenet.us: sudo python3 publish_release.py STAGE [--publish].
Only Alchemist's Folly catalog/files/card change; no credentials read.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import sys
import tempfile
from pathlib import Path


def sha(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def atomic(path: Path, data: bytes, mode: int = 0o644) -> None:
    fd, name = tempfile.mkstemp(prefix="." + path.name + ".", dir=path.parent)
    try:
        with os.fdopen(fd, "wb") as f:
            os.fchmod(f.fileno(), mode)
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        os.replace(name, path)
    finally:
        Path(name).unlink(missing_ok=True)


def main() -> None:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("stage", type=Path)
    p.add_argument("--publish", action="store_true")
    a = p.parse_args()
    stage = a.stage.resolve()
    m = json.loads((stage / "manifest.json").read_text())
    public = stage / "public"

    assert m["room_rom_id"] == "ALCHEMST" and m["file_name"] == "ALCHEMST.UZE"
    for name, digest in m["files"].items():
        assert Path(name).name == name and sha((public / name).read_bytes()) == digest, name
    blob = (public / m["file_name"]).read_bytes()
    assert sha(blob) == m["sha256"] and len(blob) == m["file_size"]

    sys.path.insert(0, "/opt/uzenet/uzenet-api")
    from app import UzeNetApplication
    from account_store import AccountStore

    UzeNetApplication._validate_uze_blob(blob)
    assert UzeNetApplication._validate_uzenet_release_identity(blob, m["room_rom_id"], m["build"])

    s = AccountStore.__new__(AccountStore)
    s.database_path = "/var/lib/uzenet/accounts.db"
    with s.connect() as db:
        actor = db.execute(
            "SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'"
        ).fetchone()
        assert actor, "Founder account not found"

    old = s.get_official_rom_by_room_id(m["room_rom_id"], include_unpublished=True)
    site = Path("/opt/uzenet/uzenet-site")
    page = site / "roms.html"
    html = page.read_bytes()
    text = html.decode()
    card = (stage / "card.html").read_text().rstrip()
    match = re.search(r'  <section class="card pageCard" id="alchemistsfolly">.*?</section>', text, re.S)
    assert text.count('id="alchemistsfolly"') == int(match is not None)
    assert match is not None or text.count('<main class="narrow wide">') == 1

    if not a.publish:
        print(json.dumps({
            "ready": True,
            "old_id": old["id"] if old else None,
            "sha256": m["sha256"],
            "bytes": len(blob),
        }))
        return

    if not (stage / "catalog-before.json").exists():
        atomic(stage / "catalog-before.json", json.dumps(old, indent=2).encode(), 0o600)
    if not (stage / "roms-before.html").exists():
        atomic(stage / "roms-before.html", html, 0o600)

    target = site / "downloads" / m["directory"]
    target.parent.mkdir(exist_ok=True)
    tmp = Path(tempfile.mkdtemp(prefix="." + m["directory"] + "-", dir=target.parent))
    try:
        for name in m["files"]:
            shutil.copyfile(public / name, tmp / name)
            (tmp / name).chmod(0o644)
        tmp.chmod(0o755)
        if target.exists():
            shutil.rmtree(target)
        os.rename(tmp, target)
    finally:
        if tmp.exists():
            shutil.rmtree(tmp)

    romdir = Path("/var/lib/uzenet/roms")
    rom = romdir / ("alchemistsfolly-" + m["sha256"] + ".uze")
    if not rom.exists():
        atomic(rom, blob, 0o640)
        owner = romdir.stat()
        os.chown(rom, owner.st_uid, owner.st_gid)
    assert sha(rom.read_bytes()) == m["sha256"]

    current = s.get_official_rom_by_room_id(m["room_rom_id"], include_unpublished=True)
    assert current == old and page.read_bytes() == html, "Catalog/page changed during staging; rerun preflight"
    if old is None:
        row = s.create_official_rom(
            actor[0], m["room_rom_id"], m["build"], m["title"], m["version"],
            m["description"], m["release_notes"], m["file_name"], rom.name,
            len(blob), m["sha256"], "ssh-maintenance",
        )
    elif old["sha256"] != m["sha256"] or old["build"] != m["build"]:
        row = s.update_official_rom(
            actor[0], old["id"], m["room_rom_id"], m["build"], m["title"], m["version"],
            m["description"], m["release_notes"], m["file_name"], rom.name,
            len(blob), m["sha256"], "ssh-maintenance",
        )
    else:
        row = old
    assert row["published"] and row["sha256"] == m["sha256"]

    card = card.replace("@ROM_ID@", str(row["id"]))
    if match:
        new = text[:match.start()] + card + text[match.end():]
    else:
        new = text.replace('<main class="narrow wide">', '<main class="narrow wide">\n' + card, 1)
    assert page.read_bytes() == html, "Downloads page changed during publication"
    if new != text:
        atomic(page, new.encode())

    result = {
        "published": True,
        "id": row["id"],
        "room_rom_id": m["room_rom_id"],
        "build": m["build"],
        "sha256": m["sha256"],
        "bytes": len(blob),
        "download": f"https://uzenet.us/api/roms/{row['id']}/download",
        "release": f"https://uzenet.us/downloads/{m['directory']}/",
        "source": "https://github.com/weber21w/uzenet-main/tree/main/client-programs/AlchemistsFolly",
    }
    atomic(stage / "published.json", json.dumps(result, indent=2).encode())
    print(json.dumps(result))


if __name__ == "__main__":
    main()
