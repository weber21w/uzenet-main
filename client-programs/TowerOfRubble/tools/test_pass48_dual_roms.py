#!/usr/bin/env python3
"""Static regressions for the MIDI/EX ROM split and EX SPI-RAM tail."""

from __future__ import annotations

import hashlib
import subprocess
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
MAKEFILE = (ROOT / "default" / "Makefile").read_text()
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
HEADER = (ROOT / "TowerOfRubble.h").read_text()
MIXER = (ROOT / "adpcmMixer" / "spiram_adpcm.c").read_text()
RESTORE_H = (ROOT / "mode3Ex" / "tor_spiram_restore.h").read_text()
RESTORE_C = (ROOT / "mode3Ex" / "tor_spiram_restore.c").read_text()
UZENET_H = (ROOT / "uzenet.h").read_text()
UZENET_C = (ROOT / "uzenet.c").read_text()
SD_CFG = (ROOT / "data" / "sd-resource-gen.cfg").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def macro_int(text: str, name: str) -> int:
    marker = f"#define {name}"
    line = next(line for line in text.splitlines() if line.startswith(marker))
    return int(line[len(marker):].strip().rstrip("U"))


def test_generator() -> None:
    mode3 = r'''
#include "uzebox.h"
#if (RTLIST_ENABLE != 0)
extern struct BgRestoreStruct ram_tiles_restore[];
#endif
void BlitSprite(void){
 u16 ramPtr = 0; u8 bt = 0;
 #if (RTLIST_ENABLE != 0)
 ram_tiles_restore[free_tile_index].addr = (&vram[ramPtr]);
 ram_tiles_restore[free_tile_index].tileIndex = bt;
 #endif
 vram[ramPtr] = free_tile_index;
}
void ProcessSprites(){
 free_tile_index = user_ram_tiles_c;
 for (u8 i = 0; i < MAX_SPRITES; i++){ BlitSprite(); }
 /* restore BG tiles */
 #if (SPRITES_VSYNC_PROCESS != 0)
 RestoreBackground();
 #endif
}
'''
    with tempfile.TemporaryDirectory() as tmp:
        base = Path(tmp)
        kernel = base / "kernel"
        output = base / "generated"
        (kernel / "videoMode3").mkdir(parents=True)
        (kernel / "videoMode3" / "videoMode3.c").write_text(mode3)
        (kernel / "uzeboxVideoEngine.c").write_text(
            '#include "videoMode3/videoMode3.c"\n'
        )
        subprocess.run(
            [
                "python3",
                str(ROOT / "tools" / "build_mode3_ex.py"),
                "--kernel",
                str(kernel),
                "--output",
                str(output),
            ],
            check=True,
        )
        generated = (output / "videoMode3" / "videoMode3.c").read_text()
        require("TorSpiRestoreWrite(free_tile_index, ramPtr, bt);" in generated,
                "generated blitter does not write SPI restore records")
        require("TorSpiRestoreWriteStart(user_ram_tiles_c);" in generated,
                "generated ProcessSprites does not open the record stream")
        require("TorSpiRestoreWriteEnd();" in generated,
                "generated ProcessSprites does not close the record stream")


def main() -> None:
    require("GAME = TOWRUB" in MAKEFILE and "GAME = TOWRUBEX" in MAKEFILE,
            "dual ROM output names are missing")
    require("make) VARIANT" not in MAKEFILE, "malformed recursive make syntax")
    require("$(MAKE) VARIANT=BASE build" in MAKEFILE and
            "$(MAKE) VARIANT=EX build" in MAKEFILE,
            "isolated BASE/EX build targets are missing")
    require("-DTOR_BUILD_EX=$(TOR_BUILD_EX)" in MAKEFILE,
            "variant selector is not passed to C")

    base_info = (ROOT / "gameinfo.properties").read_text()
    ex_info = (ROOT / "gameinfo-ex.properties").read_text()
    require("spiram=" not in base_info and "esp8266=" not in base_info,
            "standalone metadata still requires expansion hardware")
    require("spiram=2" in ex_info and "esp8266=default" in ex_info,
            "EX metadata does not request SPI RAM and ESP8266")

    require("-DUART=1" in MAKEFILE and
            "-DUART_RX_BUFFER_SIZE=16" in MAKEFILE and
            "-DUART_TX_BUFFER_SIZE=8" in MAKEFILE,
            "EX UART ring sizes are not 16 RX / 8 TX")
    require("-DUART_RX_BUFFER=1" not in MAKEFILE and
            "-DUART_TX_BUFFER=1" not in MAKEFILE,
            "obsolete UART buffer-enable defines remain")
    require("-DRTLIST_ENABLE=0" in MAKEFILE and
            "-DSPRITES_VSYNC_PROCESS=0" in MAKEFILE,
            "EX does not disable the SRAM restore list and ISR sprite pass")
    require("soundMixerCustom.o" in MAKEFILE and
            "uzeboxSoundEngine.o" in MAKEFILE,
            "variant sound-engine objects are missing")
    require("-Wl,-u,Uzenet_Update" in MAKEFILE and "uzenet.o" in MAKEFILE,
            "EX Uzenet client is not retained in the link")

    custom = (ROOT / "customMixer" / "soundMixerCustom.s").read_bytes()
    require(hashlib.sha256(custom).hexdigest() ==
            "26325b72fc734bae05acd6e8e4f03d56cc95fda8a35b3d2f64cdd46d91840041",
            "custom mixer no longer matches the supplied file")

    require("ProcessSprites();" in SOURCE and
            "TorSpiRestoreBackground();" in SOURCE,
            "EX sprite processing does not bracket VSYNC")
    require("TorSpiRestoreWriteStart" in RESTORE_C and
            "TorSpiRestoreWriteEnd" in RESTORE_C,
            "SPI restore stream is not bounded")
    require("vram[offset] = SpiRamSeqReadU8();" in RESTORE_C,
            "SPI restore records do not restore VRAM")

    un_end = 0xEE00 + 1024 + 1024 + 16 + 64 + (13 * 4) + (2 * 2 * 256)
    restore_start = macro_int(RESTORE_H, "TOR_SPI_RESTORE_OFFSET")
    click_start = macro_int(HEADER, "TOR_SPI_SFX_CLICK_OFFSET")
    require(un_end == restore_start == 64132,
            "Uzenet and sprite-restore SPI ranges are not contiguous")
    require(click_start == restore_start + (31 * 3),
            "menu effects do not begin after all restore records")
    require("TOR_SPI_SFX_END_OFFSET <= 0xFE00U" in HEADER,
            "menu effects are not bounded below persistent SPI data")
    require("UzenetSpiTailRangeCheck" in UZENET_H and
            "uzenet_SpiRamTxP" not in UZENET_C,
            "Uzenet tail bound or function spelling is stale")

    click = (ROOT / "data" / "pcm" / "menu-click.raw").read_bytes()
    blip = (ROOT / "data" / "pcm" / "menu-blip.raw").read_bytes()
    require(len(click) == 645 and len(blip) == 1876,
            "supplied menu PCM lengths changed")
    require("menu-click.raw,0,0,6,NULL" in SD_CFG and
            "menu-blip.raw,0,0,6,NULL" in SD_CFG,
            "menu effects are not 2-bit ADPCM DAT resources")
    require("TorAdpcmSfxStart" in MIXER and "TorAdpcmDecodeSfx" in MIXER,
            "EX menu overlay voice is missing")
    require("mix_buf[mix_pos+i] = 128;" in MIXER,
            "custom mixer bank is not cleared before foreground decoding")

    require(not (ROOT / "default" / "eeprom.bin").exists(),
            "default/eeprom.bin must not be packaged")
    test_generator()
    print("PASS: dual ROM links, EX UART/mixer, SPI sprite restore, and menu ADPCM")


if __name__ == "__main__":
    main()
