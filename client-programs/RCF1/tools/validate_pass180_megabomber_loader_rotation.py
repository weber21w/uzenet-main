#!/usr/bin/env python3
from pathlib import Path
import re, subprocess, tempfile
from PIL import Image, ImageOps

r=Path(__file__).resolve().parents[1]
mk=(r/'default/Makefile').read_text()
main=(r/'RcProAm.c').read_text()
video=(r/'videoModeRcProAm/videoMode.c').read_text()
loader=(r/'audio/m18_audio_loader.c').read_text()
boot=(r/'audio/m18_bootfs.c').read_text()
booth=(r/'audio/m18_bootfs.h').read_text()
orient=(r/'assets/car_orientations.h').read_text()

checks={
    'MegaBomber-derived BootFs module linked': 'm18_bootfs.o' in mk and (r/'audio/m18_bootfs.c').exists(),
    'cold loader enters FAT before SPI-RAM probe': boot.index('ferr=fat_init(&fs)') < boot.index('spi_banks=SpiRamInitGetSize()'),
    'SD explicitly released before SPI-RAM probe': boot.index('M18SDRelease();',boot.index('ferr=fat_init(&fs)')) < boot.index('spi_banks=SpiRamInitGetSize()'),
    'shared-idle helper leaves SPI clock untouched': 'void M18BootFsSharedSpiIdle(void)' in boot and 'SPCR' not in boot.split('void M18BootFsSharedSpiIdle(void)',1)[1].split('}',1)[0],
    'max-rate helper exists only after FAT': 'void M18BootFsSpiRamEarlySetup(void)' in boot and 'SPCR=(1<<SPE)|(1<<MSTR);' in boot,
    'initial FAT path has no proactive 36-frame delay': 'WaitVsync(36);' not in loader,
    '36-frame delay restricted to error-4 recovery': 'if(err==4u && recover_acmd41_timeout(fs))' in boot and 'WaitVsync(36);' in boot,
    'FAT state persisted outside sector buffer': '#define M18_FS_STATE_BANK 1u' in boot and '#define M18_FS_STATE_ADDR 0x5000u' in boot and 'save_state(&fs);' in boot,
    'bulk copy disables active rendering only after FAT state': loader.index('M18BootFsGetState(&fs)') < loader.index('M18BootFsFastRenderBegin()'),
    'bulk copy uses resident FAT sector traversal': 'M18FSReadSector(&fs)' in loader and 'M18FSNextSector(&fs)' in loader,
    '4 MiB requirement retained': 'M18_SPI_RAM_BANKS_REQUIRED ?= 64' in mk,
    'video init preserves bootloader SPI timing in ADPCM build': '#if !M18_ADPCM4' in video and 'resident loader\'s SD timing still intact' in video,
    'main startup preserves bootloader SPI timing in ADPCM build': '#if !M18_ADPCM4' in main.split('static inline void prepare_shared_spi_bus(void)',1)[1].split('}',1)[0],
    '64-orientation demo state': 'uint8_t car_angle8[TEST_CAR_COUNT]={0u,64u,128u,192u};' in main,
    'continuous full-circle rotation': 'car_angle8[i]=(uint8_t)(car_angle8[i]+2u);' in main and 'car_angle8[i]>>2' in main,
}
failed=False
for k,v in checks.items():
    print(('PASS' if v else 'FAIL'),k)
    failed |= not v

# Preserve the user's exact 64-entry orientation construction and verify it
# against whole-frame Mode-18 flips, as in pass179.
img=Image.open(r/'assets/car_sprites.png').convert('RGB')
rows=[]
for line in orient.splitlines():
    m=re.match(r'\s*\{([^}]*)\}, /\*\s*(\d+) \*/',line)
    if m:
        rows.append([int(x.strip()) for x in m.group(1).split(',')])
if img.size!=(16,272) or len(rows)!=64:
    print('FAIL car source/table dimensions',img.size,len(rows)); failed=True
else:
    ok=True
    for o,row in enumerate(rows):
        flipx=(33<=o<=63)
        flipy=(17<=o<=48)
        tiled=Image.new('RGB',(16,16))
        for pos,tile_id in enumerate(row):
            f=tile_id//4; q=tile_id&3
            src=img.crop((0,f*16,16,f*16+16))
            qx=(q&1)*8; qy=(q>>1)*8
            tile=src.crop((qx,qy,qx+8,qy+8))
            if flipx: tile=ImageOps.mirror(tile)
            if flipy: tile=ImageOps.flip(tile)
            tiled.paste(tile,((pos&1)*8,(pos>>1)*8))
        frame=min(row)//4
        whole=img.crop((0,frame*16,16,frame*16+16))
        if flipx: whole=ImageOps.mirror(whole)
        if flipy: whole=ImageOps.flip(whole)
        if tiled.tobytes()!=whole.tobytes():
            ok=False; print('FAIL orientation equivalence',o); break
    print(('PASS' if ok else 'FAIL'),'all 64 car orientations remain exact')
    failed |= not ok

# The generic compositor itself must still compile with flips on/off.
base=['gcc','-std=c99','-Wall','-Wextra','-Werror','-O2',
      '-DM18_DIRECT_ROW_STREAM=1','-DM18_KEEP_RAM_TILES_LIST=0',
      '-DM18_RAM_TILES=36','-DM18_MAX_SPRITES=16',
      '-DM18_MAX_SPRITE_WIDTH=64','-DM18_MAX_SPRITE_HEIGHT=64',
      '-DM18_SPRITE_MASKS=1','-DM18_DISPLAY_LIST=1','-DM18_SPRITE_VIEW_MASKS=1','-DM18_MAX_SPLITS=4']
with tempfile.TemporaryDirectory() as td:
    td=Path(td)
    for fl in ('0','1'):
        try:
            subprocess.run(base+[f'-DM18_SPRITE_FLIPS={fl}','-c',str(r/'rcproam_spivram_mode.c'),'-o',str(td/f'm18_{fl}.o')],check=True)
            print('PASS strict host compositor compile flips='+fl)
        except subprocess.CalledProcessError:
            failed=True

raise SystemExit(1 if failed else 0)
