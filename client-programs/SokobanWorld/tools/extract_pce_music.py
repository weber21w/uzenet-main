#!/usr/bin/env python3
"""Extract verbatim original PCE sound tables, wavetables, and all 17 BGM tracks
from resources/Soukoban World (Japan).pce."""
from pathlib import Path
import argparse
import hashlib

ROOT = Path(__file__).resolve().parents[1]
DEFAULT_ROM = ROOT / "resources" / "Soukoban World (Japan).pce"

# Verbatim HuC6280 virtual address ranges in Bank 0C ($A000-$BFFF) + Bank 0D ($C000-$DFFF)
REG1_BASE = 0xAD99
REG1_END  = 0xB0F8  # 863 bytes: SFX scripts, VolEnv, Vib, Priority, Track ptrs/hdrs, Drums, PitchEnv
PERIOD_BASE = 0xBD04
PERIOD_END  = 0xBDAC  # 168 bytes (84 x uint16_t LE)
WAVE_BASE   = 0xBDAE
WAVE_END    = 0xBECE  # 288 bytes (9 x 32-byte 5-bit waves)
SONG_BASE   = 0xBECE
SONG_END    = 0xDF76  # 8360 bytes (all 17 BGM tracks verbatim + 2B peek sentinel)

def rom_slice(rom: bytes, vaddr_start: int, vaddr_end: int) -> bytes:
    # Bank 0C maps $A000..$BFFF; Bank 0D maps $C000..$DFFF
    b0c = rom[0x0C * 8192 : 0x0D * 8192]
    b0d = rom[0x0D * 8192 : 0x0E * 8192]
    mem = b0c + b0d  # $A000..$DFFF
    return mem[vaddr_start - 0xA000 : vaddr_end - 0xA000]

def fmt_c_bytes(data: bytes, per_line: int = 16) -> str:
    lines = []
    for i in range(0, len(data), per_line):
        chunk = data[i:i+per_line]
        lines.append("    " + ", ".join(f"0x{b:02X}" for b in chunk) + ",")
    return "\n".join(lines)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--rom", type=Path, default=DEFAULT_ROM)
    ap.add_argument("--out-dir", type=Path, default=ROOT / "pce_audio")
    args = ap.parse_args()

    rom = args.rom.read_bytes()
    if len(rom) != 131072:
        raise SystemExit(f"Expected 131072-byte PCE ROM, got {len(rom)}")

    reg1    = rom_slice(rom, REG1_BASE, REG1_END)
    periods = rom_slice(rom, PERIOD_BASE, PERIOD_END)
    waves   = rom_slice(rom, WAVE_BASE, WAVE_END)
    songs   = rom_slice(rom, SONG_BASE, SONG_END)

    # Sanity verify Wave 8 == Wave 0 at 2x frequency
    w0 = list(waves[0:32])
    w8 = list(waves[8*32:9*32])
    assert w8 == [w0[(i * 2) & 31] for i in range(32)], "Wave 8 is not 2x Wave 0!"

    args.out_dir.mkdir(parents=True, exist_ok=True)

    # Build combined verbatim blob for Coprocessor (and host test):
    # Layout: [reg1 (863 B)] [periods (168 B)] [waves (288 B)] [songs (8358 B)] = 9677 B
    blob = reg1 + periods + waves + songs
    (args.out_dir / "pce_music_blob.bin").write_bytes(blob)
    (args.out_dir / "pce_songs.bin").write_bytes(songs)

    # Centered signed 8-bit wavetables for AVR 256-byte page (Waves 0..7 only;
    # Wave 8 uses Wave 0 at 2x phase step!).
    # Scale (v - 15.5) * 4 -> [-62..+62] so 6 channels * vol(0..63) * sample(-62..+62)
    # via mulsu >> 8 gives [-15..+15] per channel, 6 channels = [-90..+90],
    # safely inside [-128..+127] with rich SNR and zero overflow!
    avr_waves = bytearray()
    for wi in range(8):
        for si in range(32):
            v = waves[wi * 32 + si]  # 0..31
            s = int(round((v - 15.5) * 4.0))
            avr_waves.append(s & 0xFF)
    assert len(avr_waves) == 256

    # Authentic HuC6280 PSG 5-bit logarithmic volume curve (~1.5 dB/step)
    # vol=0 -> 0; vol=31 -> 63 (AVR linear gain) or 255 (coproc gain)
    vol_avr = [0] + [max(1, int(round(63.0 * (10.0 ** (-1.5 * (31 - v) / 20.0))))) for v in range(1, 32)]
    vol_u8  = [0] + [max(1, int(round(255.0 * (10.0 ** (-1.5 * (31 - v) / 20.0))))) for v in range(1, 32)]

    # Header for AVR Flash PROGMEM + shared constants
    hdr = f"""/* Auto-generated from Soukoban World (Japan).pce (SHA256 {hashlib.sha256(rom).hexdigest()[:16]}).
 * Do not edit manually; regenerate via tools/extract_pce_music.py. */
#ifndef PCE_ROM_TABLES_H
#define PCE_ROM_TABLES_H

#include <stdint.h>

#define PCE_REG1_BASE    0x{REG1_BASE:04X}u
#define PCE_REG1_LEN     {len(reg1)}u
#define PCE_PERIOD_BASE  0x{PERIOD_BASE:04X}u
#define PCE_PERIOD_LEN   {len(periods)}u
#define PCE_WAVE_BASE    0x{WAVE_BASE:04X}u
#define PCE_WAVE_LEN     {len(waves)}u
#define PCE_SONG_BASE    0x{SONG_BASE:04X}u
#define PCE_SONG_LEN     {len(songs)}u
#define PCE_BLOB_LEN     {len(blob)}u

/* Authentic Soukoban World (PCE) track & SFX IDs */
#define PCE_TRACK_STOP        0x00u
#define PCE_SFX_CURSOR        0x01u
#define PCE_SFX_CONFIRM       0x02u
#define PCE_SFX_TICK          0x03u
#define PCE_SFX_PUSH          0x04u
#define PCE_SFX_TARGET        0x05u
#define PCE_SFX_STEP          0x06u
#define PCE_SFX_INVALID       0x07u
#define PCE_BGM_SOUTHPOLE     0x08u
#define PCE_BGM_AMERICA       0x09u
#define PCE_BGM_BONUS         0x0Au
#define PCE_BGM_JAPAN         0x0Bu
#define PCE_BGM_CHINA         0x0Cu
#define PCE_BGM_EGYPT         0x0Du
#define PCE_BGM_ENDING        0x15u
#define PCE_BGM_LEVELCLEAR    0x16u
#define PCE_BGM_ALLCLEAR      0x17u
#define PCE_BGM_TITLE         0x18u

#define PCE_ENV_VIB_BASE   0xAE21u
#define PCE_ENV_VIB_LEN    184u
#define PCE_DRUM_PENV_BASE 0xB008u
#define PCE_DRUM_PENV_LEN  240u

#ifdef PCE_DEFINE_TABLES

#ifdef __AVR__
#include <avr/pgmspace.h>
#define PCE_PROGMEM PROGMEM
#else
#define PCE_PROGMEM
#endif

/* Region 1 ($AD99..$B0F7): SFX scripts, VolEnv, Vib, Priority, Song/SFX ptrs, Drums, PitchEnv */
const uint8_t pce_reg1_data[{len(reg1)}] PCE_PROGMEM = {{
{fmt_c_bytes(reg1)}
}};

/* 12-bit HuC6280 note period table ($BD04..$BDAB, 84 entries LE) */
const uint8_t pce_period_data[{len(periods)}] PCE_PROGMEM = {{
{fmt_c_bytes(periods)}
}};

/* Authentic HuC6280 5-bit log volume table -> linear 0..63 (for AVR mulsu) */
const uint8_t pce_vol_avr[32] PCE_PROGMEM = {{
    {", ".join(str(x) for x in vol_avr)}
}};

/* Authentic HuC6280 5-bit log volume table -> linear 0..255 (for Coprocessor APU) */
const uint8_t pce_vol_u8[32] PCE_PROGMEM = {{
    {", ".join(str(x) for x in vol_u8)}
}};

#ifndef __AVR__
/* Raw 9 x 32-byte 5-bit wavetables ($BDAE..$BECE) */
const uint8_t pce_waves_raw[{len(waves)}] = {{
{fmt_c_bytes(waves)}
}};
#endif

#elif defined(PCE_DEFINE_HOT_TABLES)

#ifdef __AVR__
#include <avr/pgmspace.h>
#define PCE_PROGMEM PROGMEM
#else
#define PCE_PROGMEM
#endif

/* Hot per-frame tables in PROGMEM (592 B total) -> zero SD reads for env/vib/drum/penv/periods! */
static const uint8_t pce_env_vib_data[184] PCE_PROGMEM = {{
{fmt_c_bytes(reg1[136:320])}
}};

static const uint8_t pce_drum_penv_data[240] PCE_PROGMEM = {{
{fmt_c_bytes(reg1[623:863])}
}};

static const uint8_t pce_period_data[{len(periods)}] PCE_PROGMEM = {{
{fmt_c_bytes(periods)}
}};

#endif /* PCE_DEFINE_TABLES / PCE_DEFINE_HOT_TABLES */
#endif /* PCE_ROM_TABLES_H */
"""
    (args.out_dir / "pce_rom_tables.h").write_text(hdr)

    # Also write AVR 256-byte-aligned wavetable assembly include for soundMixerPce.s
    asm_lines = [
        "/* Auto-generated 256-byte-aligned PCE wavetables (Waves 0..7, signed [-62..+62]).",
        " * Wave 8 is identical to Wave 0 at 2x frequency (handled in foreground pitch step). */",
        '.section .text.pce_waves,"ax",@progbits',
        ".balign 256",
        ".global pce_avr_waves",
        "pce_avr_waves:",
    ]
    for wi in range(8):
        chunk = avr_waves[wi*32:(wi+1)*32]
        asm_lines.append(f"    /* Wave {wi} */")
        for off in range(0, 32, 16):
            asm_lines.append("    .byte " + ", ".join(f"0x{b:02X}" for b in chunk[off:off+16]))
    (args.out_dir / "pce_waves_avr.inc").write_text("\n".join(asm_lines) + "\n")

    print(f"Extracted PCE sound data: reg1={len(reg1)}B periods={len(periods)}B waves={len(waves)}B songs={len(songs)}B total={len(blob)}B")

if __name__ == "__main__":
    main()
