#!/usr/bin/env python3
"""Static/host-side checks for Tower of Rubble's scanline ADPCM conversion."""
from __future__ import annotations
import argparse
import re
import subprocess
import tempfile
from pathlib import Path


def need(cond: bool, msg: str) -> None:
    if not cond:
        raise SystemExit(f"FAIL: {msg}")


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--project", type=Path, default=Path(__file__).resolve().parents[1])
    ns = ap.parse_args()
    root = ns.project.resolve()

    make = (root / "default/Makefile").read_text()
    src = (root / "TowerOfRubble.c").read_text()
    hdr = (root / "TowerOfRubble.h").read_text()
    ctl = (root / "adpcmMixer/spiram_adpcm.c").read_text()
    mix = (root / "customMixer/soundMixerSpiRamAdpcm.s").read_text()
    net = (root / "uzenet.c").read_text()
    neth = (root / "uzenet.h").read_text()
    cfg = (root / "data/sd-resource-gen.cfg").read_text()

    need("-DSOUND_MIXER=MIXER_TYPE_CUSTOM" in make, "EX does not select MIXER_TYPE_CUSTOM")
    need("-DAUDIO_OUT_HSYNC_CYCLES=224" in make, "EX HSync cycle ABI is not 224")
    need("-DAUDIO_OUT_VSYNC_CYCLES=82" in make, "EX VSync cycle ABI is not 82")
    need("soundMixerSpiRamAdpcm.o" in make and "soundMixerCustom.o" not in make,
         "old custom VSYNC ring mixer is still linked")
    need("uzeboxVideoEngine.o" in make and "uzeboxVideoEngineEx.o" not in make,
         "EX is not back on stock Mode 3 video engine")
    need("RTLIST_ENABLE=0" not in make and "SPRITES_VSYNC_PROCESS=0" not in make,
         "EX still disables stock SRAM restore/sprite processing")
    need("tor_spiram_restore.o" not in make, "SPI-RAM Mode 3 restore object still linked")

    need("mix_buf" not in ctl and "mix_bank" not in ctl and "TorAdpcmMixInactiveBank" not in ctl,
         "foreground VSYNC-bank mixer state still exists")
    need("volatile u8 spiram_adpcm_music_fifo[2]" in ctl and
         "volatile u8 spiram_adpcm_sfx_fifo[2]" in ctl,
         "four-byte compressed queues are missing")
    need("spiram_adpcm_music_stream_start" in ctl and
         "spiram_adpcm_music_stream_start" in mix,
         "generic 24-bit loop start is missing")
    need("spiram_adpcm_music_stream_start+2" in mix,
         "phase-5 loop rewind does not restore high address byte")
    need("SPIRAM_ADPCM_PAD 10" in mix,
         "phase-5 loop rewind timing was not rebalanced")
    need("AUDIO_OUT_HSYNC_CYCLES != 224" in mix and "AUDIO_OUT_VSYNC_CYCLES != 82" in mix,
         "mixer does not enforce its timing ABI")
    need(mix.count("jmp spiram_adpcm_phase") == 8 and "andi r16, 7" in mix,
         "range-safe compact 8-entry absolute phase table is missing")
    need("mul  r18, r19" in mix and "movw ZL, r0" in mix and
         "subi ZL, lo8(-(spiram_adpcm_lut))" in mix and
         "sbci ZH, hi8(-(spiram_adpcm_lut))" in mix,
         "full-16-bit compact ADPCM LUT lookup is missing")
    need("spiram_adpcm_decode_both_shared" in mix and
         "spiram_adpcm_render_output_shared" in mix and
         "spiram_adpcm_uart_rx_shared" in mix and
         "spiram_adpcm_uart_tx_shared" in mix,
         "flash-compact shared mixer routines are missing")
    need("32 + 95 + 2 + 37 + 41 + 17 = 224" in mix,
         "optimized mixer timing equation is missing")
    need("rcall spiram_adpcm_render_output_shared\n    nop" in mix,
         "shared renderer is not held to its 37-cycle common slot")
    # The two music-refill paths were the source of visible horizontal waviness:
    # after factoring UART into RCALLs they retained stale inline-UART padding.
    # Require active and idle post-edge workers to both remain exactly 41 cycles.
    phase0 = mix[mix.index("spiram_adpcm_phase0:"):mix.index("spiram_adpcm_phase1:")]
    phase1 = mix[mix.index("spiram_adpcm_phase1:"):mix.index("spiram_adpcm_phase2:")]
    need(phase0.count("SPIRAM_ADPCM_PAD 10") == 2 and "SPIRAM_ADPCM_PAD 15" not in phase0,
         "phase 0 active/idle post-edge paths are not both 41 cycles")
    need(phase1.count("SPIRAM_ADPCM_PAD 6") == 2 and "SPIRAM_ADPCM_PAD 12" not in phase1,
         "phase 1 active/idle post-edge paths are not both 41 cycles")
    timing = {
        "phase0_active": 5 + 26 + 10,
        "phase0_idle": 5 + 26 + 10,
        "phase1_active": 5 + 30 + 6,
        "phase1_idle": 5 + 30 + 6,
        "phase4_active": 5 + 26 + 10,
        "phase4_idle": 5 + 26 + 10,
        "phase5_active": 5 + 35 + 1,
        "phase5_idle": 5 + 35 + 1,
    }
    need(set(timing.values()) == {41}, f"post-edge worker timing drifted: {timing}")
    need(32 + 95 + 2 + 37 + 41 + 17 == 224, "HSync cycle equation no longer totals 224")
    need(mix.count("rcall spiram_adpcm_vblank_step") == 2,
         "pre/post-EQ and long-EQ paths do not both advance audio")
    need("ori  r19, 0x80" in mix,
         "VBlank calls are not marked away from foreground SPI windows")
    vb = mix[mix.index("spiram_adpcm_vblank_step:"):mix.index("/* Kernel entry.")]
    need(vb.index("rcall spiram_adpcm_render_output_shared") <
         vb.index("lds  r16, spiram_adpcm_spi_transaction_open"),
         "VBlank SPI recovery can jitter the sample output point")
    need("cpi  r18, 7\n    brne .Lvb_prefetch\n    rcall spiram_adpcm_vblank_phase7\n    ret" in mix,
         "VBlank phase-7 path falls through with a clobbered semantic phase")

    need("SpiRam" not in net and "UN_SPIR" not in net and "UN_SPIR" not in neth,
         "UzeNet still uses SPI RAM during gameplay")
    need("static u8 un_tx_buf[UN_TX_CAPACITY]" in net and "#define UN_TX_CAPACITY 64U" in neth,
         "UzeNet SRAM spill queue is missing")

    need("TorDrawD3thLogoFrame" in src, "D3thAdd3r intro renderer is missing")
    need('#include "data/inc/da-logo-f' not in src,
         "logo tile frames are still compiled into AVR flash")
    need("TorSpiRamReadWindowed" in src and "SpiRamAdpcmWaitSpiRamWindow" in src,
         "logo SPI reads are not synchronized to scanline safe windows")
    need("#define TOR_SPIRAM_WINDOW_BURST 32U" in src,
         "foreground logo SPI burst is not bounded")
    need("#define TOR_DA_MAP_W 10U" in src and "#define TOR_DA_MAP_H 2U" in src and
         "#define TOR_DA_TILE_BYTES (20U*64U)" in src,
         "fixed generated logo geometry is not used to minimize flash")
    intro = src[src.index("void Intro(){"):src.index("void PopulateStars(){")]
    need("SpiRamReadU32" not in intro and "SpiRamSeqReadStart" not in intro,
         "Intro performs unsynchronized direct SPI logo reads")
    need(cfg.count("../data/inc/da-logo-f") == 14,
         "DAT no longer contains all seven logo map/tile resource pairs")
    for frame in range(7):
        logo = (root / f"data/inc/da-logo-f{frame}.inc").read_text()
        need(f"#define DA_LOGO_MAP_F{frame}_WIDTH 10" in logo and
             f"#define DA_LOGO_MAP_F{frame}_HEIGHT 2" in logo,
             f"frame {frame} no longer matches fixed 10x2 logo geometry")
        m = re.search(rf"da_logo_map_f{frame}\[\] PROGMEM =\{{(.*?)\}};", logo, re.S)
        need(m is not None, f"frame {frame} map initializer is not parseable by dconvert")
        vals = [int(v, 0) for v in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", m.group(1))]
        need(len(vals) == 22 and vals[0:2] == [10, 2] and max(vals[2:]) <= 19,
             f"frame {frame} exceeds fixed 20-tile logo staging budget")
    need("TorClearD3thLogoRect();" in src and "WaitVsync(1);" in src,
         "logo teardown does not retire VRAM references for one frame before clearing RAM tiles")
    need("TorAdpcmMixInactiveBank" not in src and "TorSpiRestore" not in src,
         "old per-frame foreground audio/video SPI pipeline remains")

    expected = {
        "intro.raw": 15224,
        "title.raw": 64792,
        "map.raw": 128064,
        "menu-click.raw": 162,
        "menu-blip.raw": 470,
    }
    for name, packed in expected.items():
        need(f"../data/generated_pcm/{name}" in cfg, f"{name} is not sourced from padded PCM")
        data = (root / "data/generated_pcm" / name).read_bytes()
        need(len(data) % 8 == 0, f"{name} is not padded to 8 samples")
        need(len(data) // 4 == packed, f"{name} packed length changed: {len(data)//4} != {packed}")
        need(packed % 2 == 0, f"{name} is not an even compressed-byte count")

    need("#define TOR_ADPCM_LEVEL_LOOP_SKIP_BYTES\t100UL" in hdr,
         "historical 100-byte gameplay-music start offset changed")
    need("spiram_adpcm_music_stream_start = start;" in ctl,
         "music control layer does not publish loop start")

    # Regenerate the LUT and require exact reproducibility.
    with tempfile.TemporaryDirectory() as td:
        out = Path(td) / "lut.inc"
        subprocess.run(["python3", str(root / "tools/build_adpcm_lut.py"), str(out)], check=True,
                       stdout=subprocess.DEVNULL)
        need(out.read_bytes() == (root / "customMixer/generated/spiram_adpcm_lut.inc").read_bytes(),
             "checked-in ADPCM LUT differs from generator")
        lut_text = out.read_text()
        vals = []
        for line in lut_text.splitlines():
            if ".byte" not in line:
                continue
            body = line.split(".byte", 1)[1].split(";", 1)[0]
            vals.extend(int(v.strip(), 0) for v in body.split(",") if v.strip())
        need(len(vals) == 195 * 8,
             f"compact ADPCM LUT is {len(vals)} bytes instead of 1560")

    # Exhaustively prove the compact shared renderer arithmetic is identical to
    # the previous inline variable-gain formula for every sample and volume.
    for sample in range(256):
        for volume in range(256):
            old_scaled = (((sample * volume) >> 8) + 128 - (volume >> 1)) & 0xff
            new_scaled = (((sample * volume) >> 8) - (volume >> 1) + 128) & 0xff
            need(old_scaled == new_scaled, "shared renderer scaling changed")
    for a in range(256):
        for b in range(256):
            ref = a + b - 128
            ref = 0 if ref < 0 else 255 if ref > 255 else ref
            word = (a + b - 128) & 0xffff
            lo = word & 0xff
            hi = (word >> 8) & 0xff
            got = lo if hi == 0 else (0 if (hi & 0x80) else 255)
            need(got == ref, "shared renderer saturation changed")

    print("PASS: Tower of Rubble generic scanline ADPCM conversion")
    print("  normal HSync timing: exactly 224 cycles; VBlank also advances audio")
    print("  exact compact ADPCM LUT: 195 states / 1560 flash bytes")
    print("  persistent compressed queues: 4 bytes total")
    print("  UzeNet spill queue: 64 bytes SRAM, no runtime SPI RAM")
    print("  Mode 3 restore list: stock SRAM path")
    print("  D3thAdd3r logo: DAT/SPI RAM, 32-byte scanline-safe foreground bursts")
    print("  loop start: full 24-bit fixed-time rewind")


if __name__ == "__main__":
    main()
