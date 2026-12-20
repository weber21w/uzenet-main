from pathlib import Path
root=Path(__file__).resolve().parents[1]
c=(root/'RcProAm.c').read_text()
mk=(root/'default'/'Makefile').read_text()
main=c[c.index('int main(void)'):]
loop=main[main.rindex('for(;;)'):]
checks={
    'wait starts loop': loop.index('WaitVsync(1);') < loop.index('ReadControllers();'),
    'logic before camera': loop.index('ReadControllers();') < loop.index('prepare_track_camera(camera_x,camera_y);'),
    'camera before sprites': loop.index('prepare_track_camera(camera_x,camera_y);') < loop.index('ProcessSpritesCustom(cars);'),
    'no second wait after logic': loop.count('WaitVsync(1);') == 1,
    'custom 36 tiles intact': '#define RCPROAM_VM_RAM_TILES 36' in (root/'rcproam_spivram_mode.h').read_text(),
    'stock pool only disabled': '-DRAM_TILES_COUNT=0' in mk and '-DSPRITES_AUTO_PROCESS=0' in mk,
    'flash background copy': 'memcpy_P(dst' in c and 'rcproam_track_tiles' in c,
    'paired map id transaction': 'SpiRamSeqReadStart' in c and 'for(uint8_t i=0;i<count;i++) ids[i]=SpiRamSeqReadU8();' in c and 'SpiRamSeqReadEnd' in c,
}
for k,v in checks.items():
    print(('PASS' if v else 'FAIL')+': '+k)
if not all(checks.values()): raise SystemExit(1)
