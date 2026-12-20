#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
a=(R/'audio/m18_audio_loader.c').read_text()
start=a.index('uint8_t M18AudioLoadBegin(void)')
end=a.index('uint8_t M18AudioLoadStep(void)',start)
b=a[start:end]
pre=b[:b.index('if(!M18BootFsInit())')]
post=b[b.index('RcProAmVmSetDiagnostic(M18_LOAD_DIAG_SPI)'):]
assert 'SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);' in pre
assert 'm18_loading_lines=RCPROAM_VM_VISIBLE_H_PX;' in pre
assert 'm18_loading_raster=1u;' in pre
assert 'ClearVsyncFlag();\n    WaitVsync(1);' in pre
assert 'm18_audio_spi_banks=M18BootFsSpiRamBanks();' in post
assert 'if(m18_audio_spi_banks<M18_AUDIO_REQUIRED_BANKS)' in post
assert 'm18_loading_lines=M18_LOADING_LINES;' in post
assert 'SetRenderingParameters(FIRST_RENDER_LINE,M18_LOADING_LINES);' in post
assert post.index('if(m18_audio_spi_banks<M18_AUDIO_REQUIRED_BANKS)') < post.index('m18_loading_lines=M18_LOADING_LINES;')
assert post.index('m18_loading_lines=M18_LOADING_LINES;') < post.index('SetRenderingParameters(FIRST_RENDER_LINE,M18_LOADING_LINES);')
assert 'WaitVsync(1);' not in post
assert 'ClearVsyncFlag();' not in post
step=a[a.index('uint8_t M18AudioLoadStep(void)'):a.index('uint8_t M18AudioLoadFromUze(void)')]
assert 'WaitVsync(' not in step
print('PASS: 192-line Bootlib/SPI init, then direct matched 8-line loader window with no post-init VSync wait')
