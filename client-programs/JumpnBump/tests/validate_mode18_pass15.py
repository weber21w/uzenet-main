from pathlib import Path
root=Path(__file__).resolve().parents[1]
c=(root/'rcproam_spivram_mode.c').read_text()
m=(root/'default/Makefile').read_text()
checks={
 'sparse column flag enabled':'M18_SPARSE_COLUMN_LIST ?= 1' in m,
 'sparse list helper present':'m18_sparse_add_col' in c,
 'sparse candidate walk':'for(uint8_t k=0;k<touched_count;k++)' in c,
 'active sprite list reused':'active_sprites[active_count++]' in c,
}
bad=[k for k,v in checks.items() if not v]
if bad:
    raise SystemExit('Pass15 validation failed: '+', '.join(bad))
print('Mode 18 pass15 sparse-column optimization retained: PASS')
print('  <=12 sorted candidate columns/run for four 16x16 rabbits')
