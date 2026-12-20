from pathlib import Path
r=Path(__file__).resolve().parents[1]
c=(r/'RcProAm.c').read_text()
checks={
 'fresh wait exists':'static void WaitFreshVsync(void)' in c,
 'stale flag discarded':'ClearVsyncFlag();\n    while(!GetVsyncFlag()){ RcpFrontendPump(); }\n    ClearVsyncFlag();' in c,
 'main uses fresh wait':'WaitFreshVsync();' in c[c.index('for(;;)'):],
 'no old global sorted insert':'insert_ram_cell_sorted' not in c,
 'row local lookup':'find_ram_cell_in_row' in c,
 'row_start reused':'rcproam_vm_row_start[row]=rcproam_vm_ram_tile_used;' in c,
 '36 tiles retained':'#define RCPROAM_VM_RAM_TILES 36' in (r/'rcproam_spivram_mode.h').read_text(),
}
for k,v in checks.items():
 print(('PASS ' if v else 'FAIL ')+k)
 if not v: raise SystemExit(1)
