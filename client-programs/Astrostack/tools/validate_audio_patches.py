#!/usr/bin/env python3
"""Static structural checks for Astrostack's Uzebox audio patch table."""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

PATCH_DEF_RE = re.compile(
    r"const\s+char\s+patch(\d{2})\[\]\s+PROGMEM\s*=\s*\{(.*?)\};",
    re.DOTALL,
)
PATCH_TABLE_RE = re.compile(
    r"const\s+struct\s+PatchStruct\s+patches\[\]\s+PROGMEM\s*=\s*\{(.*?)\};",
    re.DOTALL,
)
PATCH_ENTRY_RE = re.compile(
    r"\{\s*(\d+)\s*,\s*([^,]+)\s*,\s*patch(\d{2})\s*,\s*([^,]+)\s*,\s*([^}]+)\}"
)


def parse_int_macro(header: str, name: str) -> int | None:
    match = re.search(
        rf"^\s*#define\s+{re.escape(name)}\s+(\d+)u?\b",
        header,
        re.MULTILINE,
    )
    return int(match.group(1)) if match else None


def strip_comments_and_literals(text: str) -> str:
    pattern = re.compile(
        r"/\*.*?\*/|//[^\n]*|\"(?:\\.|[^\"\\])*\"|'(?:\\.|[^'\\])*'",
        re.DOTALL,
    )
    return pattern.sub("", text)


def brace_error(text: str) -> str | None:
    depth = 0
    for offset, char in enumerate(strip_comments_and_literals(text)):
        if char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth < 0:
                line = text.count("\n", 0, offset) + 1
                return f"unexpected closing brace near line {line}"
    if depth:
        return f"unbalanced braces: final nesting depth is {depth}"
    return None


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("patches", type=Path)
    parser.add_argument("--header", type=Path, required=True)
    args = parser.parse_args()

    text = args.patches.read_text(encoding="utf-8")
    header = args.header.read_text(encoding="utf-8")
    errors: list[str] = []

    structural_error = brace_error(text)
    if structural_error:
        errors.append(structural_error)

    definitions = {int(number): body for number, body in PATCH_DEF_RE.findall(text)}
    if not definitions:
        errors.append("no patchXX command streams were found")

    table_match = PATCH_TABLE_RE.search(text)
    entries: list[tuple[int, str, int, str, str]] = []
    if not table_match:
        errors.append("PatchStruct patches[] table was not found")
    else:
        entries = [
            (int(kind), pcm.strip(), int(number), start.strip(), end.strip())
            for kind, pcm, number, start, end in PATCH_ENTRY_RE.findall(table_match.group(1))
        ]

    if definitions:
        ordered_defs = sorted(definitions)
        expected_defs = list(range(ordered_defs[-1] + 1))
        if ordered_defs != expected_defs:
            errors.append("patch command streams are not contiguous from patch00")

    if entries:
        entry_numbers = [number for _, _, number, _, _ in entries]
        if entry_numbers != list(range(len(entries))):
            errors.append("patch table entries are not ordered contiguously from patch00")
        if len(entries) != len(definitions):
            errors.append(
                f"patch table has {len(entries)} entries but {len(definitions)} streams exist"
            )

    first = parse_int_macro(header, "AS_SFX_FIRST")
    last = parse_int_macro(header, "AS_SFX_LAST")
    score_first = parse_int_macro(header, "AS_SFX_SCORE_FIRST")
    score_last = parse_int_macro(header, "AS_SFX_SCORE_LAST")
    if first is None or last is None:
        errors.append("AS_SFX_FIRST/AS_SFX_LAST were not found in AstroPile.h")
    elif first > last:
        errors.append("AS_SFX_FIRST is greater than AS_SFX_LAST")
    else:
        by_number = {
            number: (kind, pcm, start, end)
            for kind, pcm, number, start, end in entries
        }
        for number in range(first, last + 1):
            body = definitions.get(number)
            entry = by_number.get(number)
            label = f"patch{number:02d}"
            if body is None:
                errors.append(f"{label} command stream is missing")
                continue
            if entry is None:
                errors.append(f"{label} table entry is missing")
                continue

            kind, pcm, _, pcm_length = entry
            if kind != 2:
                errors.append(f"{label} is type {kind}; custom SFX must be type 2")
            if "AS_PCM_WAVE_PTR" not in pcm:
                errors.append(f"{label} is not routed to a channel-5 PCM wave")
            if "AS_PCM_WAVE_BYTES" not in pcm_length:
                errors.append(f"{label} does not use AS_PCM_WAVE_BYTES")
            if "PC_WAVE" in body:
                errors.append(f"{label} contains PC_WAVE, which is invalid on channel 5")

            cut_at = body.rfind("PC_NOTE_CUT")
            end_at = body.rfind("PATCH_END")
            if cut_at < 0 or end_at < 0 or cut_at > end_at:
                errors.append(f"{label} must execute PC_NOTE_CUT before PATCH_END")

        if score_first is None or score_last is None:
            errors.append("AS_SFX_SCORE_FIRST/AS_SFX_SCORE_LAST were not found")
        elif score_first < first or score_last > last:
            errors.append("scoring patch range lies outside AS_SFX_FIRST..AS_SFX_LAST")
        elif (score_last - score_first + 1) != 10:
            errors.append("scoring patch range must contain exactly 10 contiguous patches")
        else:
            for number in range(score_first, score_last + 1):
                entry = by_number.get(number)
                if entry is None:
                    errors.append(f"score patch{number:02d} table entry is missing")
                elif "AS_PCM_WAVE_PTR(4)" not in entry[1]:
                    errors.append(f"score patch{number:02d} must use the scoring wavetable")

        highest = max(definitions, default=-1)
        if last != highest:
            errors.append(
                f"AS_SFX_LAST is {last}, but highest defined patch is {highest}"
            )

    if errors:
        print("Astrostack audio patch validation failed:", file=sys.stderr)
        for error in errors:
            print(f"  {error}", file=sys.stderr)
        return 1

    print(
        f"Astrostack audio patch validation passed: {len(entries)} contiguous patches; "
        f"custom SFX {first}-{last} are safe type-2 channel-5 streams; "
        f"score ladder {score_first}-{score_last} is contiguous."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
