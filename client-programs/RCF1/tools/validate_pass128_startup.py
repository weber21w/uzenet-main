#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
main=(ROOT/'RcProAm.c').read_text()
mode=(ROOT/'videoModeRcProAm/videoMode.c').read_text()
glue=(ROOT/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
hdr=(ROOT/'videoModeRcProAm/videoMode.h').read_text()
info=(ROOT/'gameinfo.properties').read_text()
checks={
 'SD CS PD6 is driven high before use': all(x in mode for x in ('PORTD |= _BV(PD6);','DDRD  |= _BV(DDD6);')),
 'SPI RAM CS PA4 is driven high before use': all(x in mode for x in ('PORTA |= _BV(PA4);','DDRA  |= _BV(DDA4);')),
 'SPI is configured master at F_CPU/2': '(1<<SPE)|(1<<MSTR)' in mode and '(1<<SPI2X)' in mode,
 'foreground reasserts shared-bus idle state': 'prepare_shared_spi_bus' in main and 'PORTD |= _BV(PD6);' in main and 'PORTA |= _BV(PA4);' in main,
 'stock destructive SpiRamInit sweep removed': 'if(!SpiRamInit' not in main and 'SpiRamInit();' not in main,
 'probe checks low 64K bank': 'SpiRamWriteU8(0,0x0000,0x5a);' in main and 'SpiRamReadU8(0,0x0000)!=0x5a' in main,
 'probe checks independent high 64K bank': 'SpiRamWriteU8(1,0x0000,0xa5);' in main and 'SpiRamReadU8(1,0x0000)!=0xa5' in main,
 'persistent diagnostic state exported': 'rcproam_vm_diag_color' in mode and 'rcproam_vm_diag_color' in hdr,
 'diagnostic is rendered from VMODE_FUNC': all(x in glue for x in ('rcproam_vm_diag_color','out  PIXOUT,r16')),
 'red means SPI probe failure': 'RcProAmVmSetDiagnostic(0x07);' in main,
 'green means geometry failure': 'RcProAmVmSetDiagnostic(0x38);' in main,
 'blue marks map/cache construction': 'RcProAmVmSetDiagnostic(0xc0);' in main,
 'diagnostic clears before raster ready': main.index('RcProAmVmSetDiagnostic(0);', main.index('RcProAmVmCommit();')) < main.index('RcProAmVmSetReady(1);'),
 'UZE still requests two 64K SPI banks': 'spiram=2' in info,
}
bad=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS ' if v else 'FAIL ')+k)
if bad: raise SystemExit(1)
print(f'PASS {len(checks)} pass128 startup checks')
