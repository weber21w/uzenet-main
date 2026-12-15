#!/usr/bin/env python3
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
mk=(ROOT/'default'/'Makefile').read_text()
gameinfo=(ROOT/'gameinfo.properties').read_text()
glue=(ROOT/'videoModeRcProAm'/'videoModeRcProAmSpiVramKernelGlue.s').read_text()
game=(ROOT/'JumpnBump.c').read_text()

# Mode18 must not inherit AVR linker relaxation. It may remain on the legacy
# Mode-3 branch because that raster does not use this custom absolute-CALL ABI.
assert re.search(r'LDFLAGS\s*=.*-Wl,-gc-sections\s*$', mk, re.M)
assert 'ifeq ($(JNB_MODE18),0)\nLDFLAGS += -Wl,--relax\nendif' in mk
# The first/global LDFLAGS assignment itself must not contain --relax.
ldline=re.search(r'^LDFLAGS\s*=.*$', mk, re.M).group(0)
assert '--relax' not in ldline

for define in ('RCPROAM_DIAG_240=1','RCPROAM_SPI_TILE_DIAG=0',
               'RCPROAM_SPI_FLASH_TILES=1','RCPROAM_ADPCM4=0','M18_ADPCM4=0'):
    assert define in mk, define
assert 'spiram=2' in gameinfo

# These calls are deliberately absolute and cycle-accounted in the source.
assert 'call hsync_pulse' in glue
assert 'call rcproam_vm_render_scanline_hot' in glue
assert 'fixes the hot-renderer\n * call-site range with an absolute CALL' in glue

# Startup raster must remain disabled until after the first complete game frame.
init=re.search(r'static u8 jnb_init_mode18_video\(void\)(.*?)static void WaitFreshVsync',game,re.S).group(1)
assert 'RcProAmVmSetReady(1u)' not in init
main=re.search(r'int main\(void\)(.*)',game,re.S).group(1)
r=main.find('RcProAmVmSetReady(1u);')
assert main.find('JnbRenderGame();') < r
assert r < main.find('for(;;)', r)
print('Mode 18 timing/source validation: PASS')
print('  linker relaxation disabled for cycle-counted Mode 18')
print('  absolute CALL timing contract retained')
print('  SPI-RAM UZE metadata present')
print('  first active field published only after full frame preparation')

# Pass 10: heavyweight game logic must happen before the fresh-VSync wait; only
# the SPI/compositor commit is allowed after it.  This protects the single
# Mode-18 scratch set from beginning late in the preparation interval.
loop_start=main.find('const u8 advanced = JnbStepGame();')
loop=main[loop_start:]
assert loop.find('JnbStepGame()') < loop.find('WaitFreshVsync();')
assert loop.find('WaitFreshVsync();') < loop.find('jnb_commit_render_state_m18();')
prep=re.search(r'static void jnb_prepare_render_state_m18\(void\)(.*?)static void jnb_commit_render_state_m18',game,re.S).group(1)
assert 'SpiRam' not in prep and 'M18ProcessSprites' not in prep and 'M18PrepareCamera' not in prep
commit=re.search(r'static void jnb_commit_render_state_m18\(void\)(.*?)#endif',game,re.S).group(1)
assert 'M18PrepareCamera' in commit and 'M18ProcessSprites' in commit
print('  game/physics staging moved before fresh VSync; SPI/compositor commit after it')

# Pass 11: the custom raster must publish the stock-kernel render envelope, and
# the default silent build must use the no-buffer 135/68-cycle sync stub.
assert 'SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);' in main
assert 'JNB_M18_SYNC_STUB ?= 1' in mk
assert 'SOUND_MIXER=MIXER_TYPE_CUSTOM' in mk
assert 'AUDIO_OUT_HSYNC_CYCLES=135' in mk and 'AUDIO_OUT_VSYNC_CYCLES=68' in mk
sync=(ROOT/'scanlineMixer'/'soundMixerM18Sync.s').read_text()
assert '.space MIX_BUF_SIZE' not in sync and 'mix_buf:' not in sync
assert 'ldi  r16,128' in sync
print('  shortened 168-line kernel rendering window explicitly published')
print('  default Mode-18 sync mixer is constant-silence and bufferless')

# Pass 12: the normal gameplay build must compile the proven full-field
# foreground overrun guard. Runtime SPI/compositor work is bracketed by the
# SPI-free raster gate so the active field can never consume half-built state.
assert 'M18_LOADING_RASTER ?= 1' in mk
assert 'M18_VISIBLE_LINES ?= 168' in mk
assert 'M18_LOADING_LINES ?= $(M18_VISIBLE_LINES)' in mk
assert '-DM18_VISIBLE_LINES=$(M18_VISIBLE_LINES)' in mk
assert '-DM18_LOADING_RASTER=$(M18_LOADING_RASTER)' in mk
assert '-DM18_LOADING_LINES=$(M18_LOADING_LINES)' in mk
assert 'm18_loading_raster = 1u;' in main
assert 'm18_loading_raster = 0u;' in main
commit_pos=main.find('jnb_commit_render_state_m18();')
assert main.rfind('m18_loading_raster = 1u;',0,commit_pos) >= 0
assert main.find('m18_loading_raster = 0u;',commit_pos) > commit_pos
assert '.Lrcp_loading_entry:' in glue
print('  shortened-field SPI-free foreground overrun guard enabled around runtime commit')
