#!/usr/bin/env python3
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
src = (ROOT / "TowerOfRubble.c").read_text()

def require(cond, msg):
    if not cond:
        raise SystemExit(msg)

require("static void TorCustomMixerDisable(void)" in src,
        "missing disable helper")
require("static void TorCustomMixerEnable(void)" in src,
        "missing enable helper")
init_start = src.index("static void TorCustomMixerInit")
init_end = src.index("}\n#else", init_start)
init = src[init_start:init_end]
require("TorCustomMixerDisable();" in init,
        "EX mixer init must leave output disabled during boot intro")
require("tor_sound_enabled = 1;" not in init,
        "EX mixer init must not enable sound immediately")
load_start = src.index("u8 LoadSpiRamSong")
load_end = src.index("static void TorStartTitleMusic", load_start)
load = src[load_start:load_end]
require(load.index("TorCustomMixerDisable();") < load.index("TorAdpcmStart("),
        "song load should disable output before ADPCM start")
require(load.index("TorAdpcmMixInactiveBank();") < load.index("TorCustomMixerEnable();"),
        "song load should prime a bank before enabling output")
intro_start = src.index("u32 intro_start")
intro_end = src.index("for(u8 frame=0", intro_start)
intro = src[intro_start:intro_end]
require("TorCustomMixerDisable();" in intro and "TorCustomMixerEnable();" in intro,
        "intro ADPCM should explicitly bracket mixer enable")
require(intro.index("TorAdpcmMixInactiveBank();") < intro.index("TorCustomMixerEnable();"),
        "intro should prime a bank before enabling audio")
quiet_start = src.index("static void TorQuietExMixerNow")
quiet_end = src.index("static void TorCustomMixerInit", quiet_start)
quiet = src[quiet_start:quiet_end]
require("TorCustomMixerDisable();" in quiet,
        "quiet helper should disable output while clearing buffers")
print("pass65 EX mixer startup guard checks passed")
