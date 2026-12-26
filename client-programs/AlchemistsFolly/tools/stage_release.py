#!/usr/bin/env python3
"""Stage ALCHEMST.UZE release artifacts into stage_rom/ for uzenet.us publication."""
import hashlib
import json
import os
import shutil
from pathlib import Path


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def main() -> None:
    proj = Path(__file__).resolve().parent.parent
    rom_src = proj / "ALCHEMST.uze"
    readme_src = proj / "README.md"
    pub_script = proj / "tools" / "publish_release.py"
    meta = json.loads((proj / "official-rom.json").read_text())

    stage = proj / "stage_rom"
    public = stage / "public"
    if stage.exists():
        shutil.rmtree(stage)
    public.mkdir(parents=True, exist_ok=True)

    blob = rom_src.read_bytes()
    rom_sha = sha256_bytes(blob)
    readme_bytes = readme_src.read_bytes()
    readme_sha = sha256_bytes(readme_bytes)

    (public / "ALCHEMST.UZE").write_bytes(blob)
    (public / "README.txt").write_bytes(readme_bytes)

    sums_text = f"{rom_sha}  ALCHEMST.UZE\n{readme_sha}  README.txt\n"
    sums_bytes = sums_text.encode("utf-8")
    sums_sha = sha256_bytes(sums_bytes)
    (public / "SHA256SUMS.txt").write_bytes(sums_bytes)

    build = int(meta["build"])
    directory = f"alchemistsfolly-build{build}"
    kib = len(blob) / 1024.0

    manifest = {
        "room_rom_id": "ALCHEMST",
        "build": build,
        "title": "Alchemist's Folly",
        "version": f"build {build} (3 Classes, Alchemy/Tech ARPG, 2-8P UzeNet Co-op & PvP)",
        "description": (
            "Grounded, 100% non-magical Diablo 2-inspired isometric ARPG for Uzebox + "
            "128 KiB SPI RAM + UzeNet ESP8266 Coprocessor. Play as Alchemist (Naphtha "
            "Firebomb, Vitriol Acid, Cryo-Brine, Quicklime Flash), Artificer (Voltaic "
            "Arc Coil, Clockwork Repeater, Pneumatic Shock-Lance, Sentry Turret), or "
            "Vanguard (Broadsword Cleave, Buckler Bash, Francisca Axe, Forge-Horn Warcry) "
            "across Ironhearth Camp, Outlaw Borderland, Foundry Catacombs, Highland Giant "
            "Stronghold, and the 2-8P Iron Crucible PvP Arena. Features level-gated skill "
            "unlocks, R1-R5 rank scaling, cross-skill synergies, field alchemy crafting, "
            "realistic enemies (Brigands, Savages, Barbarians, Rogue Pyrotechs, Ironclads, "
            "16x24 Hill Giants), 4-song dark medieval UZM1 soundtrack, Joypad/SNES Mouse/PS2 "
            "Keyboard controls, and 2-8 player UzeNet Co-op & PvP matchmaking."
        ),
        "release_notes": (
            f"Build {build}: Initial release with 3 non-magical classes, 12 skills with "
            "R1-R5 mechanical scaling, level-gated unlocks (Lv 2 / Lv 4) and class synergies, "
            "5 zones, 3 bosses including Goliath the Iron-Crowned, Diablo 2 orb HUD, "
            "mouse-clickable Stats/Skill Tree & Pack/Alchemy Bench overlays, 4-song UZM1 "
            "dark medieval soundtrack, and 2-8P UzeNet Co-op & PvP Crucible Arena."
        ),
        "file_name": "ALCHEMST.UZE",
        "file_size": len(blob),
        "sha256": rom_sha,
        "directory": directory,
        "files": {
            "ALCHEMST.UZE": rom_sha,
            "README.txt": readme_sha,
            "SHA256SUMS.txt": sums_sha,
        },
    }
    (stage / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")

    card = f"""  <section class="card pageCard" id="alchemistsfolly">
    <h2>Alchemist&rsquo;s Folly</h2>
    <p>Uzebox &middot; 2026-12-24 &middot; build {build} &middot; {kib:.1f} KiB &middot; 3 Non-Magical Classes &middot; 5 Zones &middot; 2&ndash;8P UzeNet Co-op &amp; PvP &middot; Joypad / Mouse / Keyboard &middot; Requires 128 KiB SPI RAM</p>
    <p>Grounded, 100% non-magical Diablo 2-inspired isometric ARPG powered by the UzeNet ESP8266 Coprocessor (128&times;96 doubled 16-color 4bpp SPI-RAM video + 8-voice <code>UZM1</code> dark medieval soundtrack &amp; SFX). Choose <strong>Alchemist</strong> (Naphtha Firebomb, Vitriol Acid, Cryo-Brine, Quicklime Flash), <strong>Artificer</strong> (Voltaic Arc Coil, Clockwork Repeater, Pneumatic Shock-Lance, Clockwork Sentry), or <strong>Vanguard</strong> (Broadsword Cleave, Buckler Bash, Francisca Axe, Forge-Horn Warcry) with level-gated skill unlocks, R1&ndash;R5 mechanical scaling, cross-skill synergies, field alchemy crafting, and realistic foes (Brigands, Savages, Barbarians, Rogue Pyrotechs, Ironclads, and towering 16&times;24 Hill Giants). Supports <strong>1P Solo</strong>, <strong>2&ndash;8P UzeNet Co-op</strong>, and <strong>2&ndash;8P Iron Crucible PvP</strong>.</p>
    <div class="downloadActions"><a class="btn primary" href="/api/roms/@ROM_ID@/download" download="ALCHEMST.UZE">Download ALCHEMST.UZE</a><a class="btn" href="/try/">Try in your browser</a><a class="btn" href="/downloads/{directory}/">Release details</a></div>
    <p>Copy only <code>ALCHEMST.UZE</code> to your SD card root (56.2 KiB Flash, 3.7 KiB SRAM). Fits inside physical ESP8266&rsquo;s 29 KiB DRAM heap with live UMX1 networking, or play right away in the <a href="/try/">Try UzeNet</a> web emulator.</p>
    <p>Controls: D-Pad / WASD / Mouse Left-Click moves &amp; attacks, B / K / Right-Click casts active skill, 1&ndash;4 or L/R switches skills, A / G loots &amp; interacts, Q/E or X drinks Salves/Flasks, M/I/C or SELECT opens Automap, Pack &amp; Alchemy Bench, and mouse-clickable Stats &amp; Skill Tree.</p>
    <p class="hint releaseHash">SHA-256: <code>{rom_sha}</code></p>
    <div class="downloadLinks"><a class="textLink" href="/downloads/{directory}/README.txt">Controls and README</a><a class="textLink" href="/downloads/{directory}/SHA256SUMS.txt">Checksums</a><a class="textLink" href="https://github.com/weber21w/uzenet-main/tree/main/client-programs/AlchemistsFolly">GitHub</a></div>
  </section>
"""
    (stage / "card.html").write_text(card)
    shutil.copyfile(pub_script, stage / "publish_release.py")
    print(f"Staged {stage}: ALCHEMST.UZE ({len(blob)} B, sha256={rom_sha})")


if __name__ == "__main__":
    main()
