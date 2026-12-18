from pathlib import Path
a=Path('../videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
start=a.index('.Lrcp_idle:')
end=a.index('/* --------------------------------------------------------------------- */', start)
block=a[start:end]
for x in ('rcproam_vm_diag_color','sync_flags','SYNC_FLAG_FIELD','SYNC_FLAG_VSYNC','sts  sync_flags,ZL','clr  r1','ret'):
    assert x in block, x
assert 'cbi  RCP_SPI_CS_IO' not in block
assert 'call rcproam_vm_render_scanline_hot' not in block
print('PASS: diagnostic idle publishes VSync without touching SPI-map raster')
