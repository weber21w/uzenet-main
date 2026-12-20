#!/usr/bin/env python3
"""Audit original graphics waits, pad sampling, and main-loop timing evidence."""
import argparse
from collections import Counter
import csv
from hashlib import sha256
import json
from pathlib import Path
import statistics
import struct

from rom import ROOT, Rom, source_rom, write_if_changed


def summary(values):
    return {"minimum": min(values), "median": statistics.median(values), "maximum": max(values)} if values else None


def main(args):
    root = Path(args.reference).resolve()
    meta = json.loads((root / "report.json").read_text())
    assert meta["rom_sha256"] == Rom.read(source_rom()).digest
    raw = (root / "scheduler.csv").read_bytes()
    assert sha256(raw).hexdigest() == meta["scheduler_trace_sha256"]
    video = (root / "video.bin").read_bytes()
    assert sha256(video).hexdigest() == meta["video_capture_sha256"]
    assert video[:8] == b"SPYPPU01" and (len(video)-8) % 8266 == 0
    with (root / "scheduler.csv").open() as stream:
        rows = [{k: (v if k == "pc" else int(v)) for k, v in row.items()} for row in csv.DictReader(stream)]
    assert all(a["cycles"] <= b["cycles"] for a, b in zip(rows, rows[1:])), "Unordered trace"
    services, stack, nmis, pads, waits, wait_stack = [], [], [], [], [], []
    nmi_start = pad_start = video_start = None
    video_updates = []
    for row in rows:
        pc = row["pc"]
        if pc == "8F37":
            stack.append({"start": row, "direct_pad": None})
        elif pc == "8F64":
            assert stack, "Service return without entry"
            call = stack.pop()
            begin = call["start"]
            assert all(row[r] == begin[r] for r in ("s", "a", "x", "y")), "Service register restore"
            assert call["direct_pad"] is not None, "Graphics service omitted its own pad sample"
            pad = call["direct_pad"]
            assert (pad["pad1"], pad["pad2"]) == (row["pad1"], row["pad2"]), "Returned pads differ"
            services.append((begin, row))
        elif pc == "80A6":
            assert pad_start is None, "Nested pad reader"
            pad_start = row
        elif pc == "80EE":
            assert pad_start is not None and pad_start["s"] == row["s"], "Pad reader return"
            pads.append((pad_start, row))
            pad_start = None
            if stack and row["s"] == (stack[-1]["start"]["s"]-5) & 255:
                stack[-1]["direct_pad"] = row
        elif pc == "8066":
            assert nmi_start is None, "Nested NMI"
            nmi_start = row
        elif pc == "80A4":
            assert nmi_start is not None and row["s"] == (nmi_start["s"]-1) & 255
            nmis.append((nmi_start, row))
            nmi_start = None
        elif pc == "930C":
            assert video_start is None
            video_start = row
        elif pc == "930B":
            assert video_start is not None
            video_updates.append((video_start, row))
            video_start = None
        elif pc == "9104":
            wait_stack.append(row)
        elif pc == "910E":
            assert wait_stack
            begin = wait_stack.pop()
            assert row["s"] == begin["s"] and row["queue_count"] == 0
            waits.append((begin, row))
    # The script ends on a frame boundary, possibly inside a main-loop body.
    # It must not end inside any of these bounded services or video updates.
    assert not stack and not wait_stack and nmi_start is None and pad_start is None and video_start is None
    assert len(video_updates) == (len(video)-8)//8266
    priority = (0x40, 0x80, 2, 4, 8, 0x10, 0x20, 1)
    selected = Counter()
    for index, (begin, end) in enumerate(video_updates):
        offset = 8+index*8266
        frame, cycles, _, _ = struct.unpack_from("<IIBB", video, offset)
        before = video[offset+10:offset+10+2048]
        after = video[offset+10+2048+2080:offset+10+4096+2080]
        assert (frame, cycles, before[7]) == (begin["frame"], begin["cycles"], begin["requests"])
        bit = next((p for p in priority if before[7] & p), 0)
        assert after[7] == before[7] & (255 ^ bit), "NMI must consume one priority request"
        assert after[0x84] == (before[0x84]-1) & 255
        if bit == 0x10:
            assert after[0x81] == 0
        selected[bit] += 1
    starts = [r for r in rows if r["pc"] == "9A52"]
    intervals = [(a, b) for a, b in zip(starts, starts[1:])]
    gap_counts = Counter(b["frame"]-a["frame"] for a, b in intervals)
    service_report = {}
    for selector in sorted({begin["a"] for begin, _ in services}):
        calls = [(a, b) for a, b in services if a["a"] == selector]
        service_report[f"{selector:02X}"] = {
            "calls": len(calls), "hook_elapsed_cpu_cycles": summary([b["cycles"]-a["cycles"] for a, b in calls]),
            "frame_gaps": dict(sorted(Counter(b["frame"]-a["frame"] for a, b in calls).items())),
            "queue_counts_at_entry": dict(sorted(Counter(a["queue_count"] for a, _ in calls).items())),
            "own_pad_sample_before_every_return": True}
    empty = [(a, b) for a, b in waits if a["queue_count"] == 0]
    nonempty = [(a, b) for a, b in waits if a["queue_count"] != 0]
    report = {"passed": True, "rom_sha256": meta["rom_sha256"], "trace_sha256": meta["scheduler_trace_sha256"],
              "video_capture_sha256": meta["video_capture_sha256"],
              "scope": "generated fresh-reset NTSC trace only; original service/wait/state evidence, not a finished native scheduler or all-game timing proof",
              "nmi_calls": len(nmis), "pad_reads": len(pads), "graphics_services": len(services),
              "main_loop_entries": len(starts), "main_loop_intervals": len(intervals),
              "main_loop_frame_gaps": dict(sorted(gap_counts.items())),
              "main_loop_hook_cpu_cycles": summary([b["cycles"]-a["cycles"] for a, b in intervals]),
              "one_iteration_per_vsync_would_change_source_cadence": bool(gap_counts[0]),
              "video_request_priority": [f"{p:02X}" for p in priority],
              "video_requests_consumed": {f"{p:02X}": selected[p] for p in (0, *priority)},
              "tile_flush_waits": {"calls": len(waits), "empty_at_entry": len(empty), "nonempty_at_entry": len(nonempty),
                                  "empty_hook_cpu_cycles": summary([b["cycles"]-a["cycles"] for a, b in empty]),
                                  "nonempty_hook_cpu_cycles": summary([b["cycles"]-a["cycles"] for a, b in nonempty]),
                                  "nonempty_frame_gaps": dict(sorted(Counter(b["frame"]-a["frame"] for a, b in nonempty).items()))},
              "services": service_report,
              "timing_caveat": "FCEUX exec hooks observe precharged opcode cycles; elapsed hook values need endpoint opcode corrections for exact source-cycle accounting",
              "scheduler_requirements": [
                  "Advance original CPU work time, including graphics copy/clear work and busy waits; VSync alone is not an iteration clock.",
                  "Preserve priority and one-request-per-NMI processing, $84 decrement, $0C increment and audio-driven state.",
                  "Sample both pads at every original graphics-service return and every explicit $80A6 call.",
                  "Preserve OAM staging/copy/DMA ordering and PPU queue mutations when an NMI interrupts main-thread work.",
                  "A rollback boundary needs the scheduler phase, virtual source clock, pending services and presentation rebuild state."]}
    write_if_changed(root / "scheduler-report.json", json.dumps(report, indent=2)+"\n")
    print(f"PASS: {len(nmis)} NMIs, {len(services)} graphics services with pad samples, "
          f"{len(starts)} loop entries ({gap_counts[0]} same-frame intervals), {len(waits)} flush waits")


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--reference", default=ROOT / "data/reference-scheduler")
    main(p.parse_args())
