#!/usr/bin/env python3
"""Build the explicit, credential-free frontend source and deployment manifest."""
from pathlib import Path
import gzip
import hashlib
import io
import json
import tarfile

ROOT = Path(__file__).resolve().parent
SOURCES = ("index.html", "app.js", "uzenet.js", "build.json", "README.md",
           "LICENSE", "prepare_assets.py", "test_frontend.cjs")
PUBLIC = ("index.html", "app.js", "uzenet.js", "cuzebox.js", "cuzebox.wasm",
          "build.json", "source.tar.gz", "frontend-source.tar.gz")

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def main():
    metadata = json.loads((ROOT / "build.json").read_text())
    for name in ("cuzebox.js", "cuzebox.wasm", "source.tar.gz"):
        if sha(ROOT / name) != metadata["sha256"][name]:
            raise SystemExit("Pinned emulator asset changed: " + name)
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode="w") as archive:
        for name in SOURCES:
            source = ROOT / name
            if source.is_symlink() or not source.is_file():
                raise SystemExit("Missing or unsafe source: " + name)
            blob = source.read_bytes()
            info = tarfile.TarInfo("frontend/" + name)
            info.size = len(blob)
            info.mode = 0o644
            info.mtime = 0
            archive.addfile(info, io.BytesIO(blob))
    (ROOT / "frontend-source.tar.gz").write_bytes(gzip.compress(buffer.getvalue(), mtime=0))
    manifest = {"protocol":"uzeweb-v1", "room_rom_id":"UZWEB001",
                "public_files": {name:sha(ROOT / name) for name in PUBLIC}}
    (ROOT / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    print("Prepared eight explicit public files and exact frontend source archive")

if __name__ == "__main__":
    main()
