#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
intro=(r/'intro_main.c').read_text()
boot=(r/'bootfs.c').read_text()
bl=(r/'kernel/bootlib_min.s').read_text()
h=(r/'kernel/bootlib_min.h').read_text()
need=lambda ok,msg: (_ for _ in ()).throw(SystemExit('FAIL: '+msg)) if not ok else None
need('FrontendVsyncCallback' in intro and 'SetUserPostVsyncCallback(FrontendVsyncCallback)' in intro,'loader visibility is not controlled from VSync')
need('SetRenderingParameters(LOADER_FIRST_RENDER_LINE,0U)' not in intro.split('for(;;){',1)[-1].split('MbIntroLoadProgress(1,1)',1)[0],'foreground copy loop still toggles raster by burst cadence')
need('MBFS_Read_Sector_Fast' in bl and 'MBFS_Next_Sector_Fast' in bl and 'call MB_SPI_Set_Max' in bl,'F_CPU/2 cold-loader SD wrappers missing')
need('MBFS_Read_Sector_Fast' in h and 'MBFS_Next_Sector_Fast' in h,'fast SD wrapper prototypes missing')
need('BootFsIntroReadSector' in boot and 'intro_load_fast?MBFS_Read_Sector_Fast' in boot,'fast/safe sector selection missing')
need('BootFsIntroNextSector' in boot and 'intro_load_fast?MBFS_Next_Sector_Fast' in boot,'fast/safe FAT traversal selection missing')
need('BootFsIntroLoadProblem' in boot and 'intro_load_fast=0' in boot,'verification/error fallback to safe path missing')
print('PASS: VSync-driven loader raster + F_CPU/2 verified SD fast path with F_CPU/8 fallback')
