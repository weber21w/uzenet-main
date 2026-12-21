#!/usr/bin/env python3
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile').read_text()
df=(root/'datafile.c').read_text()
bs=(root/'bootstream.s').read_text()
bh=(root/'bootstream.h').read_text()
cfg=(root/'megalemmings_config.h').read_text()

def req(cond,msg):
    if not cond: raise SystemExit('FAIL: '+msg)

req('obj/bootstream.o' in mk,'bootstream object is not linked')
req('obj/pff.o' not in mk and 'obj/diskio.o' not in mk,'Petit FatFs/diskio still linked')
req('PF_USE_LSEEK' not in mk,'obsolete Petit FatFs lseek option remains')
req('-DNO_PC_LOOP=1' in mk and '-DNO_PC_TREMOLO=1' in mk and '-DNO_PC_SLIDE=1' in mk and '-DNO_CHAN_EXPRESSION=1' in mk,
    'sound patch-player trims regressed')
req('-DNO_FADER=1' in mk,'NO_FADER regressed')
req('GetTrueRandomSeed' not in '\n'.join(p.read_text(errors='ignore') for p in [root/'link.c',root/'default/Makefile']),
    'true-random kernel dependency returned')
req('MlBoot_Init' in df and 'MlBoot_FindMega' in df and 'MlBoot_ReadPart' in df,'DataFile is not using Bootstream')
req('dataFs.bufp=displayBuffer' in df and 'dataFs.bufp=0' in df,'one-time framebuffer sector-buffer borrow is not bounded')
req('nextCluster' in df and '0x0ffffff8' in df and '0xfff8' in df,'FAT16/FAT32 cluster traversal missing')
req('BL_FAT_Init' in bs and 'BL_FAT_Select_Root' in bs and 'BL_FAT_Get_File_Cluster' in bs,'Bootloader5 FAT init/root lookup missing')
req('BL_SD_Command' in bs and 'CMD17' in bs,'partial-sector CMD17 path missing')
req('CMD0' not in bs and 'ACMD41' not in bs and 'BL_SD_Init' not in bs,'local SD initialization fallback accidentally present')
req('uint8_t *bufp' in bh and '__attribute__((packed))' in bh,'Bootloader state ABI layout is not explicit')
m=re.search(r'MEGALEMMINGS_DEPENDENCY_OFFSET\s+(\d+)UL',cfg)
req(m is not None and int(m.group(1))%512==0,'dependency offset is not sector aligned')
req('DATAFILE_SCRATCH_BYTES 16u' in (root/'datafile.h').read_text(),'16-byte transfer scratch changed')
print('PASS: Pass 76 Bootloader5-only partial-sector dependency reader')
print('  Petit FatFs + diskio removed from link')
print('  Bootloader5 >= 5.0.06 required; no local SD-init/FAT fallback')
print('  one-time 512-byte FAT buffer borrows displayBuffer before first draw')
print('  steady state: 16-byte scratch, FAT16/FAT32 cluster walker, partial CMD17 reads')
