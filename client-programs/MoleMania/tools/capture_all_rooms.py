#!/usr/bin/env python3
"""Breadth-first original-engine room capture with one Node worker per room."""

from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("rom", type=Path)
    parser.add_argument("seed", type=Path,
                        help="level1_seed_state.json from capture_level1_room4.js")
    parser.add_argument("output", type=Path)
    parser.add_argument("--node-path", type=Path, required=True,
                        help="directory containing the serverboy package")
    parser.add_argument("--max-rooms", type=int, default=4,
                        help="rooms to process this run; rerun to resume")
    parser.add_argument("--refresh-underground", action="store_true",
                        help="also revisit rooms missing an underground capture")
    args = parser.parse_args()

    args.output.mkdir(parents=True, exist_ok=True)
    states = args.output / "states"
    states.mkdir(exist_ok=True)
    worker = Path(__file__).with_name("capture_room_worker.js")
    first = states / "level1_05.json"
    if not first.exists():
        shutil.copyfile(args.seed, first)

    room_counts = (16, 18, 24, 30, 36, 42, 49, 16)
    known: dict[tuple[int, int], Path] = {}
    for state in states.glob("level*_*.json"):
        level_text, room_text = state.stem.split("_", 1)
        key = (int(level_text[5:]) - 1, int(room_text))
        if 0 <= key[0] < len(room_counts) and key[1] < room_counts[key[0]]:
            known[key] = state
    queue: list[tuple[int, int, Path]] = []
    for (level, room), state in sorted(known.items()):
        capture = args.output / f"level{level + 1}_room_{room:02}_surface.json"
        below = args.output / f"level{level + 1}_room_{room:02}_underground.json"
        attempted = args.output / f"level{level + 1}_room_{room:02}_underground.attempted"
        if not capture.exists() or (args.refresh_underground and
                                    not below.exists() and not attempted.exists()):
            queue.append((level, room, state))
    results = []
    env = os.environ.copy()
    env["NODE_PATH"] = str(args.node_path)

    processed = 0
    while queue and processed < args.max_rooms:
        level, room, state = queue.pop(0)
        completed = subprocess.run(
            ["node", str(worker), str(args.rom), str(state), str(args.output)],
            check=True, capture_output=True, text=True, env=env)
        lines = [line for line in completed.stdout.splitlines() if line.strip()]
        if not lines:
            raise RuntimeError(f"room worker returned no result for {level + 1}:{room}")
        result = json.loads(lines[-1])
        results.append(result)
        processed += 1
        print(f"captured L{level + 1} room {room:02}: "
              f"{len(result['neighbors'])} transitions")
        for neighbor in result["neighbors"]:
            key = (neighbor["level"], neighbor["room"])
            source = Path(neighbor["state"])
            if key in known:
                if source.exists():
                    source.unlink()
                continue
            if not source.exists():
                continue
            destination = states / f"level{key[0] + 1}_{key[1]:02}.json"
            source.replace(destination)
            known[key] = destination
            queue.append((key[0], key[1], destination))

    manifest = {
        "rooms": [
            {"level": level + 1, "room": room,
             "state": str(path.relative_to(args.output))}
            for (level, room), path in sorted(known.items())
        ],
        "captures": results,
    }
    (args.output / "room_manifest.json").write_text(
        json.dumps(manifest, indent=2) + "\n")
    print(f"enumerated {len(known)} rooms")


if __name__ == "__main__":
    main()
