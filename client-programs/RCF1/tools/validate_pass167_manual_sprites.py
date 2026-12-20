from pathlib import Path
root=Path(__file__).resolve().parents[1]
c=(root/'RcProAm.c').read_text()
vm=(root/'rcproam_spivram_mode.c').read_text()
mk=(root/'default/Makefile').read_text()
checks={
    '36 RAM tiles retained':'#define RCPROAM_VM_RAM_TILES 36' in (root/'rcproam_spivram_mode.h').read_text(),
    'explicit custom processor':'static void ProcessSpritesCustom' in c,
    'processor called explicitly':'ProcessSpritesCustom(cars);' in c,
    'game work before wait':c.index('ReadControllers();') < c.rindex('WaitVsync(1);') < c.rindex('ProcessSpritesCustom(cars);'),
    'sorted touched-cell insertion':'insert_ram_cell_sorted' in c and 'min_col' not in c,
    'binary tile lookup':'find_ram_cell_sorted' in c,
    'paired sequential SPI read':'SpiRamSeqReadStart' in c and 'SpiRamSeqReadU8' in c and 'SpiRamSeqReadEnd' in c,
    'up to 3 horizontal IDs':'while(run<3u' in c,
    'row heads paired':'read_map_id_run(my,tx,2u,ids);' in c,
    'stock sprite/user RAM disabled':'-DMAX_SPRITES=0' in mk and '-DRAM_TILES_COUNT=0' in mk and '-DSPRITES_AUTO_PROCESS=0' in mk,
    'reset does not clear row offsets':'for(uint8_t r=0;r<RCPROAM_VM_SCAN_ROWS;r++) rcproam_vm_row_start[r]=0;' not in vm,
    'smooth scroll validator retained':(root/'tools/validate_pass162_aligned_spi_pipeline.py').exists(),
    'RAM chain validator retained':(root/'tools/validate_pass165_ram_chain_zero.py').exists(),
}
failed=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('OK  ' if v else 'FAIL'),k)
if failed: raise SystemExit(1)
