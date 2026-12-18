from pathlib import Path
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile').read_text()
ld=(root/'audio/m18_audio_loader_simple.c').read_text()
fs=(root/'audio/m18_bootfs.c').read_text()
assert 'pff.o' not in mk
assert 'm18_bootfs.o diskio.o' in mk
assert 'disk_initialize()' in fs and 'disk_readp(' in fs
assert 'pf_mount(' not in ld and 'pf_open(' not in ld and 'pf_read(' not in ld and 'pf_lseek(' not in ld
assert 'M18BootFsSkipSectors(&load_fs,M18_UZE_RECORD_SECTORS)' in ld
assert 'M18_LOAD_SECTORS_PER_STEP 32u' in ld
assert "'R','C','P','R','O','A','M',' ','U','Z','E'" in fs
disk=(root/'audio/m18_diskio.c').read_text().split('BYTE send_cmd',1)[1]
assert disk.index('(void)SPSR;')<disk.index('(void)SPDR;')<disk.index('DESELECT();')
assert 'SetRenderingParameters(20u,224u);' in (root/'videoModeRcProAm/videoMode.c').read_text()
main=(root/'RcProAm.c').read_text().split('int main(void)',1)[1]
assert main.index('M18AudioLoadStep();')<main.index('SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);')
stock=(root/'scanlineMixer/soundMixerSpiRamAdpcm4Stock.s').read_text().split('.L4_double_path:',1)[1]
assert stock.index('ADPCM_UART_RX')<stock.index('pop r21')
print('PASS BL5 full-height SD boot, shorter gameplay window, SPI completion handoff and vertical-sync UART service')
assert 'UBRR0L=61' in (root/'rcp_online_uart.c').read_text()
assert 'RcpOnlineTime(),7u,2u' in (root/'rcp_online.c').read_text()
print('PASS 57600-baud UART divisor and seven-byte module pause tail')
print('PASS: kernel diskio + compact FAT16/FAT32 traversal retained; Pass218 uses 32-sector bursts')
