from pathlib import Path
import re, sys
root=Path(__file__).resolve().parents[1]
c=(root/'RcProAm.c').read_text()
h=(root/'rcproam_spivram_mode.h').read_text()
m=(root/'rcproam_spivram_mode.c').read_text()
a=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks=[]
def ck(name, cond):
    checks.append((name,bool(cond)))

ck('fine scalars declared', 'rcproam_vm_test_fine_x' in h and 'rcproam_vm_test_fine_y' in h)
ck('fine scalars defined', 'volatile uint8_t rcproam_vm_test_fine_x;' in m and 'volatile uint8_t rcproam_vm_test_fine_y;' in m)
ck('fine publisher exists', ('publish_test_fine_camera' in c) or ('publish_track_fine_camera' in c))
ck('aligned phase encoded as 8', 'effective_x=fine_x?fine_x:8u' in c)
ck('SPI stream starts at logical tile2', 'stream_x=(uint8_t)(tile_x+(fine_x?2u:1u))' in c)
ck('compact row pointer cache', 'rcproam_vm_hot_rows[(uint16_t)row*4u]' in c)
ck('edge cache built', 'rcproam_vm_edge_pixels[e]' in c and 'rcproam_vm_edge_pixels[e+1u]' in c)
ck('pixel movement horizontal', 'if(nx<max_x) nx++;' in c and 'if(nx) nx--;' in c)
ck('pixel movement vertical', 'if(ny<max_y) ny++;' in c and 'if(ny) ny--;' in c)
ck('renderer reads fine Y', 'lds  r12,rcproam_vm_test_fine_y' in a)
ck('row-address block 21 cycles documented', 'block is exactly 21 cycles' in a)
ck('renderer reads compact row cache', 'ldi  ZL,lo8(rcproam_vm_hot_rows)' in a)
ck('16-bit edge index', 'rol  r11' in a and 'adc  ZH,r11' in a)
ck('48-cycle replacement', 'WAIT r19,3                      /* 48 */' in a)
ck('fine renderer present', '.Lrcp_render_spi_flash_fine_240:' in a)
ck('29 full source tiles', 'ldi  r19,29' in a)
ck('effective phase dispatch 1..8', 'effective 1..8 -> table 0..7' in a)
ck('8 fine entry stubs', a.count('rjmp .Lrcp_fine_p') == 7 and 'rjmp .Lrcp_fine_full_p0         /* effective 8' in a)
ck('full tile loop receives SPI', 'in   r17,RCP_SPDR_IO' in a and 'out  RCP_SPDR_IO,r25' in a)
ck('8 suffix slots', all(f'.Lrcp_fine_suffix{i}:' in a for i in range(8)))
ck('six-cycle suffix balance', 'Taken BREQ=2 and non-taken BREQ+DEC=1+1' in a)
ck('stock post wait unchanged', 'WAIT r19,33 - CENTER_ADJUSTMENT' in a)
ck('fallback controls retained', 'RCPROAM_SPI_TILE_DIAG' in a and '.Lrcp_render_solid_240' in a)

bad=[n for n,v in checks if not v]
for n,v in checks:
    print(('PASS' if v else 'FAIL'), n)
if bad:
    sys.exit(1)
print(f'PASS {len(checks)} pass148 fine-scroll checks')
