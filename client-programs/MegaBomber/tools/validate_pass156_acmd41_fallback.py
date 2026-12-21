#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text(); a=(R/'kernel/bootlib_min.s').read_text(); h=(R/'kernel/bootlib_min.h').read_text()
assert not (R/'default/cuzebox.exe').exists(), 'default/cuzebox.exe must not ship'
assert 'BootFsRecoverAcmd41Timeout' in b
assert 'WaitVsync(36);' in b
assert 'MBSD_Command(1,0UL)' in b and 'if(err==4 && BootFsRecoverAcmd41Timeout(fs))' in b
assert 'BootFsRestoreState(&fs)' in b and 'if(preserve_spiram)' in b
assert 'uint8_t MBSD_Command(uint8_t cmd,uint32_t arg);' in h
assert 'uint8_t MBSD_ReadSector(mb_sdc_t *sds,uint32_t sector);' in h
assert '.equ BL_SD_Read_Sector_Rt,    0xF016' in a
assert 'MBSD_ReadSector:\n    call MB_SPI_Set_SD\n    call BL_SD_Read_Sector_Rt' in a
assert b.count('MBFS_Init(fs)') == 1, 'do not restart SD initialization with a second CMD0 after timeout'
assert 'spiram=2' in (R/'gameinfo.properties').read_text()
assert 'spiram=2' in (R/'gameinfo_midi.properties').read_text()
assert 'spiram=64' in (R/'gameinfo_adpcm4.properties').read_text()
print('pass156 ACMD41 timeout recovery / no cuzebox.exe: PASS')
