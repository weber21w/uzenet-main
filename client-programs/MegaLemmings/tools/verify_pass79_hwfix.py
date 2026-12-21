#!/usr/bin/env python3
from pathlib import Path
import struct
root=Path(__file__).resolve().parents[1]
asm=(root/'videoModeBumble/videoModeBumblecore.s').read_text()
boot=(root/'bootstream.s').read_text()
levels=(root/'levels.c').read_text()
dat=(root/'default/MEGALEMM.DAT').read_bytes()

def need(v,m):
    if not v: raise SystemExit('FAIL: '+m)
need('HUD_HCENTER_CYCLES - 10' in asm,'HUD first-pixel phase fix absent')
tok=boot.index('.Lbr_token_ok:'); ok=boot.index('.Lbr_ok:'); seg=boot[tok:ok]
need('call  mlboot_spi_max' not in seg,'SD payload still switches to F_CPU/2')
seg=boot[ok:boot.index('.Lbr_fail:',ok)]
need(seg.index('call  BL_SD_Release') < seg.index('call  mlboot_spi_max') < seg.index('ldi   r24,1'),'success release/max/bool sequence')
need('readExact(buf,152u)' in levels and 'readExact(buf,106u)' in levels,'two-read selector compactor absent')
# UZLP v15 header: directory count at 8, singles at 10; entry size fixed 258.
need(dat[:4]==b'UZLP' and dat[4]==15,'unexpected pack')
count=int.from_bytes(dat[10:12],'little'); singles=count-1
need(singles==591 and count==592,'unexpected level counts')
base=32; esz=258
for i in range(singles):
    e=dat[base+i*esz:base+(i+1)*esz]
    old=e[:112]+e[144:240]+e[256:258]
    # Model the new 152+106 reads and copies.
    a=e[:152]; b=e[152:]
    new=a[:112]+a[144:152]+b[:88]+b[104:106]
    need(new==old and len(new)==210,f'selector compact mismatch at {i}')
print('PASS: Pass 79 hardware fixes: HUD phase, conservative SD payload clock, and 2-read selector compaction')
