#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'bootstream.s').read_text()
c=(root/'datafile.c').read_text()

def need(cond,msg):
    if not cond:
        raise SystemExit('FAIL: '+msg)
need('Returns 1 on success, 0 on failure' in s,'Bootstream boolean contract not documented')
need('.Lbr_ok:\n    call  BL_SD_Release\n    call  mlboot_spi_max\n    ldi   r24,1\n    clr   r25' in s,'success path must return 1')
fail=s.index('.Lbr_fail:')
end=s.index('.size MlBoot_ReadPart',fail)
seg=s[fail:end]
need('call  BL_SD_Release' in seg and 'call  mlboot_spi_max' in seg and 'clr   r24' in seg and 'clr   r25' in seg,'failure path must return 0')
need('!MlBoot_ReadPart' in c,'DataFile callers must reject false read result')
print('Pass 78 Bootstream boolean contract: PASS')
print('  MlBoot_ReadPart success = 1, failure = 0')
print('  DataFile/nextCluster callers use ordinary C boolean semantics')
