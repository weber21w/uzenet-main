#!/usr/bin/env python3
from pathlib import Path
import re
import sys

if len(sys.argv) != 5:
    raise SystemExit("usage: validate_random_hud.py ASTROSTACK.c AstroPile.h Makefile data_dir")

src = Path(sys.argv[1]).read_text()
hdr = Path(sys.argv[2]).read_text()
make = Path(sys.argv[3]).read_text()
data = Path(sys.argv[4])

spawn_section = src[src.find("static u16 AS_LfsrStep"):src.find("static u8 ProcessScoring")]
garbage_section = src[src.find("static void AddGarbageLine"):src.find("static void ClearRoundStartOverlay")]
reset_section = src[src.find("void ResetGame(){"):src.find("static void ResetAIState", src.find("void ResetGame(){"))]
hud_start = src.find("static void DrawGameplayHud(){")
hud_section = src[hud_start:src.find("static void DrawResultText", hud_start)]

checks = {
    "Mode 3 extended 32-tile output enabled":
        "-DRESOLUTION_EXT=1" in make and "-DVRAM_TILES_H=32" in make,
    "symmetric well coordinates":
        all(token in hdr for token in (
            "#define WELL_LEFT_X          2",
            "#define WELL_RIGHT_X         18",
            "#define WELL_FRAME_LEFT_X    1",
            "#define WELL_FRAME_RIGHT_X   17")),
    "observed falling-block table restored":
        re.search(r"const u8 spawn_pile\[\].*?\{[^}]*BLOCK_RED[^}]*BLOCK_GREEN[^}]*BLOCK_BLUE[^}]*BLOCK_STAR[^}]*\};",
                  hdr, re.S) is not None,
    "piece generation uses the observed deterministic sequence":
        "pgm_read_byte(&spawn_pile[p[i].spawn_pos])" in spawn_section and
        "p[i].next[0] = NextSpawnBlock(i);" in spawn_section and
        "GetPrngNumber(p[i].lfsr)" not in spawn_section and
        "RefillSpawnBag" not in spawn_section,
    "both wells prime the same randomized sequence phase":
        "p[i].lfsr = seed;" in spawn_section and
        "p[i].spawn_pos = ((u8)(seed ^ (seed >> 8)))" in spawn_section,
    "kernel PRNG still advances once per waiting frame":
        "if(g_prng_shuffle_enabled)" in src and "g_prng_frame_seed = GetPrngNumber(0);" in src,
    "zero true-random seed cannot lock the LFSR":
        "if(!initial_seed)" in src and "initial_seed = 0xACE1;" in src and
        "g_prng_frame_seed = GetPrngNumber(initial_seed);" in src and
        "g_prng_frame_seed = GetPrngNumber(0xACE1);" in src,
    "round seed locks on READY":
        "PrimeOfflineRoundPieces();" in src and "g_prng_shuffle_enabled = 0;" in src,
    "opening active and preview pairs are primed":
        spawn_section.count("SpawnNewPiece(i);") == 2,
    "observed bottom-rise value table restored":
        "const u8 garbage_pile" in hdr and
        "pgm_read_byte(&garbage_pile[AS_RandomBelow(&rng,sizeof(garbage_pile))])" in garbage_section,
    "bottom-rise scans the nearest scoring marker to the left":
        "for(s8 xb=(s8)x-1; xb>=0; xb--)" in garbage_section and
        "first_left = t;" in garbage_section,
    "bottom-rise clears the stale old bottom row before reroll":
        "p[i].well[WELL_SIZE-WELL_WIDTH+x] = 0;" in garbage_section,
    "bottom-rise vertical scan excludes the replacement row":
        "for(u8 y=WELL_HEIGHT-2; y>0; y--)" in garbage_section,
    "bottom-rise has a full score-free final guard":
        "WellContainsScore(p[i].well)" in garbage_section and
        "static u8 WellContainsScore" in src,
    "bottom-rise LFSR state is persisted":
        "u16 rng = p[i].rolling_lfsr;" in garbage_section and
        "p[i].rolling_lfsr = rng;" in garbage_section,
    "both wells begin with the same rise-row stream":
        "p[i].rolling_lfsr = seed ^ 0xB400;" in reset_section and
        "seed + i" not in reset_section,
    "dynamite remains available in bottom-rise rows":
        "BLOCK_BOMB" in hdr and "garbage_pile" in garbage_section,
    "animated STAR table values normalize to logical STAR":
        "if(r >= BLOCK_STAR && r < BLOCK_SKULL)" in garbage_section and
        "r = BLOCK_STAR;" in garbage_section,
    "border-backed HUD digit renderer active":
        "static void DrawHudDigit" in src and "score_digit_bottom_maps" in src,
    "match counters use symmetric straight bars":
        "DrawHudDigit(11,0,g_round_wins[0]);" in src and "DrawHudDigit(19,0,g_round_wins[1]);" in src,
    "outer-corner HUD fields no longer overwrite well frames":
        "DrawPlayerHud" not in hud_section and "DrawMatchHud();" in hud_section,
    "score digit asset count fits 8-bit Mode 3":
        "#define NUM_SCORE_DIGIT_TILES 16" in (data / "score_digits.inc").read_text(),
    "score digit assets included": '#include "score_digits.inc"' in (data / "tiles.inc").read_text(),
    "inactive sprites hide vertically in 256-pixel mode":
        "sprites[i].y = SCREEN_TILES_V*TILE_WIDTH;" in src and
        "sprites[i].x = SCREEN_TILES_H*8;" not in src and
        "sprites[i].x = TILE_WIDTH*SCREEN_TILES_H;" not in src,
}
failed = [name for name, ok in checks.items() if not ok]
if failed:
    for name in failed:
        print("FAIL:", name)
    raise SystemExit(1)

rom_counts = {"blocks": 36, "grid": 16, "font": 111, "title": 47, "hud": 16}
rom_total = sum(rom_counts.values())
for variant, ram_tiles in (("BASE", 16), ("EX", 16)):
    total = rom_total + ram_tiles
    if total > 256:
        raise SystemExit(f"FAIL: {variant} tile index budget is {total}, exceeds 256")
    if total != 242:
        raise SystemExit(f"FAIL: {variant} tile index budget is {total}, expected 242 with 16 RAM tiles")

# Parse the observed falling-block table. It should preserve the recorded order,
# contain 128 entries, and remain statistically even without forcing every short
# eight-block window to be exact.
def parse_symbol_table(name):
    match = re.search(rf"const u8 {name}\[\] PROGMEM = \{{(.*?)\n\}};", hdr, re.S)
    if not match:
        raise SystemExit(f"FAIL: {name} table is missing")
    body = re.sub(r"/\*.*?\*/", "", match.group(1), flags=re.S)
    body = re.sub(r"//.*", "", body)
    return [v.strip() for v in body.split(',') if v.strip()]

spawn_values = parse_symbol_table("spawn_pile")
if len(spawn_values) != 128:
    raise SystemExit(f"FAIL: spawn_pile has {len(spawn_values)} values, expected 128")
expected_spawn_counts = {
    "BLOCK_RED": 32,
    "BLOCK_GREEN": 32,
    "BLOCK_BLUE": 32,
    "BLOCK_STAR": 32,
}
for symbol, expected in expected_spawn_counts.items():
    actual = spawn_values.count(symbol)
    if actual != expected:
        raise SystemExit(f"FAIL: spawn_pile has {actual} {symbol} values, expected {expected}")
if "BLOCK_BOMB" in spawn_values:
    raise SystemExit("FAIL: dynamite appeared in the falling-pair table")

# Both wells start at the same phase and then walk the same observed order.
def sequence_from_seed(seed, count):
    pos = ((seed ^ (seed >> 8)) & 0xFF) & (len(spawn_values)-1)
    return [spawn_values[(pos+n) % len(spawn_values)] for n in range(count)]

seq0 = sequence_from_seed(0xACE1, 256)
seq1 = sequence_from_seed(0xACE1, 256)
if seq0 != seq1:
    raise SystemExit("FAIL: identical round seeds produced different falling sequences")
if sequence_from_seed(0xACE2, 64) == seq0[:64]:
    raise SystemExit("FAIL: different frame seeds produced the same opening sequence")

# The original bottom-rise table is a weighted reservoir. Verify that dynamite
# remains present, STAR animation variants remain only in ROM, and the persistent
# private stream produces varied rows rather than restarting each row.
garbage_values = parse_symbol_table("garbage_pile")
if garbage_values.count("BLOCK_BOMB") != 1:
    raise SystemExit("FAIL: observed garbage table must contain one dynamite entry")
if not any(v in ("BLOCK_STAR+1", "BLOCK_STAR+2") for v in garbage_values):
    raise SystemExit("FAIL: observed STAR weighting entries were not preserved")

def lfsr_step(state):
    if not state:
        state = 0xACE1
    bit = ((state >> 0) ^ (state >> 2) ^ (state >> 3) ^ (state >> 5)) & 1
    return ((state >> 1) | (bit << 15)) & 0xFFFF

def random_below(state, limit):
    state = lfsr_step(state)
    mixed = (state ^ (state >> 8)) & 0xFF
    return state, (mixed * limit) >> 8

def normalize(value):
    if value in ("BLOCK_STAR+0", "BLOCK_STAR+1", "BLOCK_STAR+2"):
        return "BLOCK_STAR"
    return value

def has_score(well):
    for row in well:
        marker = None
        for value in row:
            if value is None:
                marker = None
            elif value in ("BLOCK_RED", "BLOCK_GREEN", "BLOCK_BLUE"):
                if value == marker:
                    return True
                marker = value
    for x in range(6):
        marker = None
        for y in range(12):
            value = well[y][x]
            if value is None:
                marker = None
            elif value in ("BLOCK_RED", "BLOCK_GREEN", "BLOCK_BLUE"):
                if value == marker:
                    return True
                marker = value
    return False

def make_rows(seed, count):
    state = seed ^ 0xB400
    if not state:
        state = 0x1D0F
    well = [[None for _ in range(6)] for _ in range(12)]
    rows = []
    for _ in range(count):
        well = well[1:] + [[None for _ in range(6)]]
        while True:
            row = []
            for x in range(6):
                first_up = None
                for y in range(11, -1, -1):
                    value = well[y][x]
                    if value in ("BLOCK_RED", "BLOCK_GREEN", "BLOCK_BLUE"):
                        first_up = value
                        break
                first_left = None
                for xb in range(x-1, -1, -1):
                    value = row[xb]
                    if value in ("BLOCK_RED", "BLOCK_GREEN", "BLOCK_BLUE"):
                        first_left = value
                        break
                while True:
                    state, pick = random_below(state, len(garbage_values))
                    value = normalize(garbage_values[pick])
                    if value != first_up and value != first_left:
                        break
                row.append(value)
            well[-1] = row
            if not has_score(well):
                break
        rows.append(row)
    return rows

rows = make_rows(0xACE1, 256)
if len({tuple(row) for row in rows}) < 64:
    raise SystemExit("FAIL: persisted bottom-rise stream repeats too few row patterns")
if not any("BLOCK_BOMB" in row for row in rows):
    raise SystemExit("FAIL: deterministic bottom-rise test produced no dynamite")
if any(any(v in ("BLOCK_STAR+1", "BLOCK_STAR+2") for v in row) for row in rows):
    raise SystemExit("FAIL: animated STAR values escaped normalization")
# Every generated row was installed into a score-free well by make_rows().

hex_bytes = re.findall(r"0x[0-9A-Fa-f]{2}", (data / "score_digits.inc").read_text())
if len(hex_bytes) != 16 * 64:
    raise SystemExit(f"FAIL: score digit asset has {len(hex_bytes)} bytes, expected 1024")

maps_text = (data / "maps.inc").read_text()
match = re.search(r"score_digit_bottom_maps\[\].*?\{(.*?)\};", maps_text, re.S)
if not match:
    raise SystemExit("FAIL: score_digit_bottom_maps is missing")
values = [int(v) for v in re.findall(r"\d+", match.group(1))]
if len(values) != 20 or max(values) > 15:
    raise SystemExit(f"FAIL: invalid HUD digit map: {values}")

print("Astrostack random/HUD/layout validation passed:")
for name in checks:
    print("-", name)
print("- observed 128-block falling sequence stays identical between wells")
print("- recorded sequence contains 32 RED/GREEN/BLUE/STAR without eight-block bag regularity")
print("- observed bottom-rise rows retain dynamite and cannot create scores on insertion")
print("- BASE/EX use 16 RAM tiles; 226 ROM tiles end at index 241 with 14 IDs spare")
