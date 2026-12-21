#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
gui=(root/'gui.h').read_text()
preview=(root/'previewstream.c').read_text()
ah=(root/'adpcm_audio.h').read_text()
ac=(root/'adpcm_audio.c').read_text()
engine=(root/'engine.h').read_text()
assert 'u8 MbAdpcmSfxBusy(void);' in ah
assert 'u8 MbAdpcmSfxBusy(void){return (spiram_adpcm_sfx_active||spiram_adpcm_sfx_pending)?1u:0u;}' in ac
local=gui[gui.index('if(StartDown(0) || ADown(0)){'):gui.index('else if(UpDown(0))')]
assert local.index('FadeOut(1,true)') < local.index('while(MbAdpcmSfxBusy())') < local.index('FadeIn(1,false)')
assert '#define PREVIEW_SPI_AUDIO_CHUNK 32U' in preview
assert 'MbAdpcmWaitVsync(1);' in preview
assert 'PreviewSpiRead((u16)(base+8u),ram_tiles,(u16)count*64U);' in preview
assert 'PreviewSpiRead(map,tmp,(u16)PREVIEW_W*PREVIEW_H);' in preview
assert 'SpiRamReadInto(0,(u16)(base+8u),ram_tiles' not in preview
assert any(x in engine for x in ('0xE7','0xE8','0xE9'))
print('pass147 title SFX / VBlank preview audio validation: PASS')
