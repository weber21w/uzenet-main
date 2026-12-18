#!/usr/bin/env python3
"""Record local renderer comparisons without rebuilding or modifying siblings."""

import argparse
import hashlib
import json
from pathlib import Path


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    project = Path(__file__).resolve().parents[1]
    root = args.reference_root.resolve()
    marble = root / "MarbleMadness"
    reports = {}
    evidence = {}
    for name in ("native", "game", "audit", "blits"):
        path = marble / f"build/marble-packed-live-v5-{name}/results.json"
        report = json.loads(path.read_text())
        mismatches = []
        for filename, expected in report["source_sha256"].items():
            source = Path(filename)
            if not source.is_absolute():
                source = marble / source
            if not source.is_file() or sha256(source) != expected:
                mismatches.append(filename)
        if mismatches:
            raise SystemExit(f"Stale {name} evidence: {mismatches}")
        if not report.get("passed", report.get("built", False)):
            raise SystemExit(f"Unsuccessful reference report: {path}")
        reports[name] = report
        evidence[name] = {
            "report": str(path),
            "sha256": sha256(path),
            "verified_source_bindings": len(report["source_sha256"]),
        }

    source_names = (
        "MarbleMadness/PACKED_COURSE_RENDERER.md",
        "MarbleMadness/experiments/packed_live_v5/copy_tile.S",
        "MarbleMadness/experiments/packed_live_v5/renderer.c",
        "MarbleMadness/experiments/packed_live_v5/kernel.py",
        "MarbleMadness/tools/check_marble_packed_live_native_v4.py",
        "MarbleMadness/tools/linked_avr_cpu.py",
        "smb1/src/smb_mainloop.c",
        "smb1/src/smb_player.c",
        "smb1/src/smb_enemy.c",
        "smb1/src/smb_tilemap.c",
        "smb1/src/smb_video.c",
        "smb1/src/smb_ram.c",
        "smb1/default/Makefile",
        "smb1/notes/pass157_changes.md",
        "smb1/notes/pass163_changes.md",
        "Zelda3/game/blit.S",
        "Zelda3/videoModeSpi/spiVram.s",
    )
    sources = {str(root / name): sha256(root / name) for name in source_names}
    spy_path = project / "data/tests/ram13-summary.json"
    spy = json.loads(spy_path.read_text())
    audit = reports["audit"]
    worst = max(reports["native"]["rows"], key=lambda row: row["total_cycles"])
    result = {
        "scope": "Read-only comparison of stored local reference evidence and source; no new runtime qualification",
        "reference_reports": evidence,
        "reference_source_sha256": sources,
        "marble": {
            key: audit[key] for key in (
                "native_fields", "maximum_native_tick_scene_draw_cycles",
                "maximum_actual_interval_cycles", "missed_deadlines",
                "maximum_live_ram_tiles", "packed_background_bytes",
                "pair_lut_sram_bytes", "compressed_sprite_bytes",
                "upper_course_actor_presentation_qualified",
                "full_campaign_complete", "full_music_frontend_qualified",
                "online_supported", "physical_hardware_qualified",
            )
        },
        "marble_worst_total_frame": {
            key: worst[key] for key in (
                "frame", "tick_cycles", "decode_cycles", "draw_cycles", "total_cycles"
            )
        },
        "marble_native_timing_convention": "Each component includes a synthetic 4-cycle CALL; total_cycles excludes those three CALLs. Add 12 for a directly called aggregate.",
        "spy_evidence": {"report": str(spy_path), "sha256": sha256(spy_path)},
        "spy": {key: spy[key] for key in (
            "native_game_clocks", "moving_sprite_composition_clocks",
            "sprite_blit_example_clocks", "program_bytes", "program_headroom",
            "full_speed_qualified", "tas_qualified",
        )},
        "interpretation": [
            "Marble uses packed flash backgrounds and 64-byte RGB RAM composites; sprite stores avoid destination pair decoding/encoding.",
            "The Marble route redraws every tick; these timings do not rely on composite-cache hits.",
            "The measured Marble trajectory is not a full-game worst-case guarantee for either game.",
            "SMB1 keeps background pixels in flash and stages level/audio streams in SPI RAM.",
            "SMB1 native frame scheduling omits NES-only PPU/OAM transfers; current player/enemy draws use tile-grid writes, not complete subpixel RAM-tile sprites.",
            "RGB RAM doubles Spy composite storage; internal VRAM/state allocation and SPI arbitration must change before adopting it at comparable tile capacity.",
            "No rendering path, asset placement, game logic, deployment package or performance claim is changed by this audit.",
        ],
    }
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + "\n")
    print(f"Verified {sum(v['verified_source_bindings'] for v in evidence.values())} reference bindings; wrote {args.output}")


if __name__ == "__main__":
    main()
