from pathlib import Path
r=Path(__file__).resolve().parents[1]
main=(r/'RcProAm.c').read_text()
loader=(r/'audio/m18_audio_loader.c').read_text()
runtime=(r/'audio/m18_adpcm4_runtime.c').read_text()
h=(r/'rcproam_spivram_mode.h').read_text()
defh=(r/'videoModeRcProAm/videoMode.def.h').read_text()
mk=(r/'default/Makefile').read_text()
asm=(r/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
'explicit audio quiesce before load':'M18AudioEnterLoadMode();' in main and 'sound_enabled=0' in runtime and 'spiram_adpcm_spi_enabled=0' in runtime,
'loading raster compile option':'M18_LOADING_RASTER' in h and 'M18_LOADING_LINES' in h and 'M18_LOADING_RASTER' in defh and '.Lrcp_loading_entry:' in asm,
'8-line diagnostic default':'M18_LOADING_LINES ?= 8' in mk and 'ldi  r23,M18_LOADING_LINES' in asm,
'FAT before render-off':loader.index('fat_init(&fs)') < loader.index('bulk_render_off();'),
'loading raster is SPI-free':'rcall .Lrcp_render_loading_240' in asm and '.Lrcp_loading_entry:' in asm and 'cbi  RCP_SPI_CS_IO' not in asm[asm.index('.Lrcp_loading_entry:'):asm.index('.Lrcp_idle:')],
'normal raster phase compensated':'WAIT r16,1336' in asm and 'WAIT r16,1339' in asm,
'bulk copy render-off':'SetRenderingParameters(FIRST_RENDER_LINE,0)' in loader,
'failure restores tiny raster':'loading_raster_restore();' in loader,
'render-off restore does not depend on mode VSync':'sync_pulse' in loader and 'wait_render_boundary();' in loader and 'WaitRenderBoundary();' in main,
'full raster restored only after map/compositor':main.index('write_track_map();') < main.index('SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);'),
'audio starts only after load':'M18AudioStartLoop();' in main and main.index('M18AudioLoadFromUze()') < main.index('M18AudioStartLoop();'),
}
for k,v in checks.items(): print(('PASS' if v else 'FAIL'),k)
if not all(checks.values()): raise SystemExit(1)
