#!/usr/bin/env python3
"""Regenerate assembly/audio.s from audio/JnbAudio.c using AVR GCC 7.3.0."""
from pathlib import Path
import argparse, hashlib, json, re, shlex, subprocess, tempfile

root = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument("--output", default=root / "assembly/audio.s", type=Path)
args = p.parse_args()

cmd = subprocess.check_output(
    ["make", "-C", str(root / "default"), "-Bn", "JNB_ALL_ASM=0", "JnbAudio.o"],
    text=True,
)
flags = next(
    shlex.split(l) for l in cmd.splitlines() if "/avr-gcc " in l and "../audio/JnbAudio.c" in l
)
flags = [
    a for a in flags
    if a not in ("-flto", "-c", "-gdwarf-2", "-fstack-usage")
    and not a.startswith("-DJNB_ALL_ASM=")
]
flags += ["-DJNB_ALL_ASM=1", "-S"]

with tempfile.TemporaryDirectory(prefix="jnb-audio-import-") as tmp:
    raw = Path(tmp) / "audio.s"
    flags[flags.index("-o") + 1] = str(raw)
    subprocess.run(flags, cwd=root / "default", check=True)
    source = raw.read_text()
    assert ".gnu.lto_" not in source

rows = []
debug = False
for line in source.splitlines():
    if re.match(r"\s*\.section\s+", line):
        debug = bool(re.match(r"\s*\.section\s+\.debug", line))
    elif re.match(r"\s*\.(text|data|bss)\b", line):
        debug = False
    if debug or re.match(r"\s*\.(file|loc|cfi_\w+|ident)\b", line):
        continue
    rows.append(line)

local_funcs = {
    m.group(1)
    for line in rows
    if (m := re.match(r"^\s*\.type\s+([A-Za-z0-9_.]+),\s*@function\b", line))
}
rows = [
    re.sub(
        r"^(\s*)(call|jmp)(\s+)([A-Za-z0-9_.]+)\s*$",
        lambda m: f"{m.group(1)}r{m.group(2)}{m.group(3)}{m.group(4)}"
        if m.group(4) in local_funcs
        else m.group(0),
        line,
    )
    for line in rows
]
args.output.write_text(
    "/* Native AVR audio + ESP8266 UZMOD coprocessor client, compiled from audio/JnbAudio.c.\n"
    " * Maintained production assembly; no LTO or runtime C frontend. */\n"
    + "\n".join(rows)
    + "\n"
)

# Update audio.h hash in BASELINE.json so check_assembly_profile.py stays in sync.
bl_path = root / "assembly/BASELINE.json"
bl = json.loads(bl_path.read_text())
for rel in ("audio/JnbAudio.h",):
    if rel in bl.get("resource_inputs", {}):
        bl["resource_inputs"][rel] = hashlib.sha256((root / rel).read_bytes()).hexdigest()
if "audio/JnbAudio.c" in bl.get("reference_c_sources", {}):
    bl["reference_c_sources"]["audio/JnbAudio.c"] = hashlib.sha256(
        (root / "audio/JnbAudio.c").read_bytes()
    ).hexdigest()
bl_path.write_text(json.dumps(bl, indent=2) + "\n")
print("Updated", args.output)
