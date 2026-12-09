#!/usr/bin/env python3
from __future__ import annotations
import argparse
from pathlib import Path

MARKER = "# UZENET ISO BUILDER ENTRY"


def find_menuentry(text: str) -> tuple[int, int, str]:
    lines = text.splitlines(keepends=True)
    start = None
    depth = 0
    saw_kernel = False
    for i, line in enumerate(lines):
        stripped = line.lstrip()
        if start is None:
            if stripped.startswith("menuentry "):
                start = i
                depth = line.count("{") - line.count("}")
                saw_kernel = ("/casper/vmlinuz" in line)
                if depth <= 0:
                    start = None
            continue
        depth += line.count("{") - line.count("}")
        if "/casper/vmlinuz" in line:
            saw_kernel = True
        if depth <= 0:
            if saw_kernel:
                return start, i + 1, "".join(lines[start:i+1])
            start = None
            saw_kernel = False
    raise SystemExit("ERROR: could not locate an Ubuntu Server menuentry containing /casper/vmlinuz")


def make_uzenet_entry(block: str) -> str:
    lines = block.splitlines(keepends=True)
    # Rename the menu entry while retaining classes/IDs and the rest of the block.
    first = lines[0]
    q1 = first.find("'")
    quote = "'"
    if q1 < 0:
        q1 = first.find('"')
        quote = '"'
    if q1 < 0:
        raise SystemExit("ERROR: unsupported GRUB menuentry title syntax")
    q2 = first.find(quote, q1 + 1)
    if q2 < 0:
        raise SystemExit("ERROR: unterminated GRUB menuentry title")
    lines[0] = first[:q1+1] + "Install UzeNet Server 26.04 LTS" + first[q2:]

    changed = False
    for i, line in enumerate(lines):
        if "/casper/vmlinuz" not in line:
            continue
        if "autoinstall" in line:
            raise SystemExit("ERROR: source Ubuntu menuentry unexpectedly already contains autoinstall")
        if " ---" in line:
            lines[i] = line.replace(
                " ---",
                r" autoinstall ds=nocloud\;s=/cdrom/uzenet/nocloud/ ---",
                1,
            )
        else:
            end = "\n" if line.endswith("\n") else ""
            body = line[:-1] if end else line
            lines[i] = body + r" autoinstall ds=nocloud\;s=/cdrom/uzenet/nocloud/" + end
        changed = True
        break
    if not changed:
        raise SystemExit("ERROR: copied GRUB entry did not contain a kernel line")
    return MARKER + "\n" + "".join(lines)


def patch(text: str) -> str:
    if MARKER in text:
        raise SystemExit("ERROR: GRUB config already contains UzeNet entry")
    start, _end, block = find_menuentry(text)
    lines = text.splitlines(keepends=True)
    return "".join(lines[:start]) + make_uzenet_entry(block) + "".join(lines[start:])


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("input", type=Path)
    ap.add_argument("output", type=Path)
    ns = ap.parse_args()
    ns.output.write_text(patch(ns.input.read_text(encoding="utf-8")), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
