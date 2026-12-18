#!/usr/bin/env python3
from pathlib import Path
import hashlib
R=Path(__file__).resolve().parents[1]

def sha(p): return hashlib.sha256((R/p).read_bytes()).hexdigest()
# Exact pass348 MegaBomber loader-kernel files. These hashes are intentionally
# pinned so future edits cannot silently turn the cold loader back into an
# approximation.
expected={
 'loader/kernel/bootlib_min.s':'277160c4a2b792f28649ba6c56ae1e985bdb128cc841d0e86654193db38acadb',
 'loader/kernel/spiram.s':'614eda7420159dff11565f114184907d2c264ecb5a2d3319063b1a322f035bd0',
 'loader/kernel/uzeboxCore.c':'d7aa2db393e751e65e17f0c51a6111f06a7dcb49760bb9301262b8ba822ff319',
}
for p,h in expected.items():
    assert sha(p)==h,(p,sha(p),h)
mk=(R/'loader/Makefile').read_text()
main=(R/'loader/loader_main.c').read_text()
boot=(R/'loader/bootfs.c').read_text()
defmk=(R/'default/Makefile').read_text()
game=(R/'RcProAm.c').read_text()
parent=(R/'gameinfo_parent.properties').read_text()
builder=(R/'tools/build_rcproam_dependency.py').read_text()

assert 'KERNEL_DIR = kernel' in mk and '-DVIDEO_MODE=1' in mk and '-DMEGABOMBER_INTRO=1' in mk
assert 'loader_bootlib_min.o: $(KERNEL_DIR)/bootlib_min.s' in mk
assert 'loader_spiram.o: $(KERNEL_DIR)/spiram.s' in mk
assert main.index('SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);') < main.index('if(!BootFsInit())')
assert main.index('if(BootFsSpiRamBanks()<64U)') < main.index('SetRenderingParameters(LOADER_FIRST_RENDER_LINE,LOADER_RENDER_LINES);')
assert '#define LOADER_RENDER_LINES 24U' in main
assert 'MBBootld_Request(&fs);' in boot
assert '#define RCP_AUDIO_SECTOR      (2U*RCP_ROM_SECTORS)' in boot
assert '#define RCP_GAME_RECORD       1U' in boot
assert 'RCPROAM_PARENT_PRELOAD=1' in defmk
adpcm_obj=defmk[defmk.index('AUDIO_OBJECTS = soundMixerM18Sync.o'):defmk.index('else',defmk.index('AUDIO_OBJECTS = soundMixerM18Sync.o'))]
for forbidden in ('m18_audio_loader.o','m18_bootfs.o','m18_bootfs_min.o'):
    assert forbidden not in adpcm_obj
assert '#if !RCPROAM_PARENT_PRELOAD' in game
assert 'dependency=RCPROAM.DAT' in parent and 'spiram=64' in parent
assert 'out=child+audio' in builder and 'ROM_SECTORS=ROM_BYTES//SECTOR' in builder
assert 'packrom rcproam_loader_patch.uze $@ $(PARENT_INFO)' in defmk
assert 'car_angle8[i]=(uint8_t)(car_angle8[i]+2u);' in game
print('PASS186: dedicated Mode-1 parent owns cold FAT/SPI init and chainloads Mode-18 child')
print('PASS186: MegaBomber bootlib_min.s, spiram.s and uzeboxCore.c are byte-identical')
print('PASS186: full raster through init; 24-line raster only after 64-bank probe')
