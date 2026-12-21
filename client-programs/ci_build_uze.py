#!/usr/bin/env python3
"""Build and stage client-programs .UZE ROMs for rolling GitHub Releases."""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
REPO_ROOT = ROOT.parent
MANIFEST_PATH = ROOT / "ci-uze-manifest.json"


def load_manifest():
    return json.loads(MANIFEST_PATH.read_text())


def detect_targets(base_sha, head_sha, requested):
    manifest = load_manifest()
    programs = manifest["programs"]
    by_name = {p["name"]: p for p in programs}

    if requested and requested != "changed":
        if requested == "all":
            return [p["name"] for p in programs]
        wanted = [x.strip() for x in requested.split(",") if x.strip()]
        missing = [x for x in wanted if x not in by_name]
        if missing:
            raise SystemExit(f"Unknown program(s) in manifest: {', '.join(missing)}")
        return wanted

    if not base_sha or set(base_sha) == {"0"}:
        return [p["name"] for p in programs]

    out = subprocess.check_output(
        ["git", "diff", "--name-only", base_sha, head_sha],
        cwd=REPO_ROOT,
        text=True,
    )
    changed_files = [ln.strip() for ln in out.splitlines() if ln.strip()]

    infra = {
        ".github/workflows/client-programs-uze.yml",
        "client-programs/ci-uze-manifest.json",
        "client-programs/ci_build_uze.py",
    }
    if any(f in infra for f in changed_files):
        return [p["name"] for p in programs]

    hits = set()
    for f in changed_files:
        parts = Path(f).parts
        if len(parts) >= 2 and parts[0] == "client-programs" and parts[1] == "fujinet-common":
            hits.update(k for k in by_name if k.startswith("fujinet-"))
        elif len(parts) >= 2 and parts[0] == "client-programs" and parts[1] in by_name:
            hits.add(parts[1])
        elif parts and parts[0] in ("custom-firmware", "uzenet-uzebox-client"):
            # Shared firmware/client headers can affect UzeNet games.
            hits.update(by_name.keys())
    return [p["name"] for p in programs if p["name"] in hits]


def build_one(name, uzebox_root, out_dir, commit, repo):
    manifest = load_manifest()
    entry = next((p for p in manifest["programs"] if p["name"] == name), None)
    if not entry:
        raise SystemExit(f"Program not in manifest: {name}")

    prog_dir = ROOT / name
    cwd = (prog_dir / entry["cwd"]).resolve()
    uzebox = Path(uzebox_root).resolve()

    env = os.environ.copy()
    env["CI_UZEBOX_ROOT"] = str(uzebox)
    env["CI_KERNEL_DIR"] = str(uzebox / "kernel")
    env["CI_UZEBIN_DIR"] = str(uzebox / "bin") + "/"
    env["CI_PACKROM"] = str(uzebox / "bin" / "packrom")
    env["PATH"] = f"{uzebox / 'bin'}:{env.get('PATH', '')}"

    print(f"=== Building {name} ({entry['asset']}) in {cwd} ===", flush=True)
    subprocess.run(entry["cmd"], cwd=cwd, env=env, shell=True, check=True)

    built_path = prog_dir / entry["output"]
    if not built_path.is_file():
        raise SystemExit(f"Expected output ROM missing after build: {built_path}")

    rom_bytes = built_path.read_bytes()
    if len(rom_bytes) < 512 or rom_bytes[:6] != b"UZEBOX":
        raise SystemExit(f"Output file does not have a valid UZEBOX header: {built_path}")

    digest = hashlib.sha256(rom_bytes).hexdigest()
    out = Path(out_dir)
    out.mkdir(parents=True, exist_ok=True)

    asset_name = entry["asset"]
    shutil.copyfile(built_path, out / asset_name)
    (out / "SHA256SUMS.txt").write_text(f"{digest}  {asset_name}\n")

    compiler = subprocess.check_output(["avr-gcc", "--version"], text=True).splitlines()[0]
    official_meta = {}
    oj = prog_dir / "official-rom.json"
    if oj.is_file():
        try:
            official_meta = json.loads(oj.read_text())
        except Exception:
            official_meta = {}

    info = {
        "name": name,
        "title": entry["title"],
        "tag": entry["tag"],
        "asset": asset_name,
        "size_bytes": len(rom_bytes),
        "rom_sha256": digest,
        "source_commit": commit,
        "source_repository": repo,
        "compiler": compiler,
        "download_url": f"https://github.com/{repo}/releases/download/{entry['tag']}/{asset_name}",
    }
    if official_meta.get("build") is not None:
        info["build"] = official_meta["build"]
    if official_meta.get("room_rom_id"):
        info["room_rom_id"] = official_meta["room_rom_id"]

    (out / "build.json").write_text(json.dumps(info, indent=2) + "\n")
    print(f"OK {name}: {asset_name} ({len(rom_bytes)} B) sha256={digest}", flush=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    sub = ap.add_subparsers(dest="cmd", required=True)

    d = sub.add_parser("detect")
    d.add_argument("--base", default="")
    d.add_argument("--head", default="HEAD")
    d.add_argument("--target", default="changed")

    b = sub.add_parser("build")
    b.add_argument("--name", required=True)
    b.add_argument("--uzebox", required=True)
    b.add_argument("--out", required=True)
    b.add_argument("--commit", default="local")
    b.add_argument("--repo", default="weber21w/uzenet-main")

    t = sub.add_parser("toolchain")
    t.add_argument("--name", required=True)

    args = ap.parse_args()
    if args.cmd == "detect":
        targets = detect_targets(args.base, args.head, args.target)
        print(json.dumps(targets))
    elif args.cmd == "toolchain":
        manifest = load_manifest()
        entry = next((p for p in manifest["programs"] if p["name"] == args.name), None)
        print((entry or {}).get("toolchain", "system"))
    elif args.cmd == "build":
        build_one(args.name, args.uzebox, args.out, args.commit, args.repo)


if __name__ == "__main__":
    main()
