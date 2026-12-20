from pathlib import Path
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile').read_text()
src=(root/'amoebax_input.c').read_text()
main=(root/'main.c').read_text()
assert '-DCONTROLLERS_VSYNC_READ=0' in mk
assert '-DSNES_MOUSE=0' in mk
assert 'amoebax_input.o' in mk
assert 'AX_InputRead(&j1,&j2)' in main
assert 'u16 ui_joy=(u16)(j1 | j2);' in main
assert 'if(ax_match.mode==AX_MODE_SINGLE) AX_MatchStep(&ax_match,(u16)(j1|j2),0u);' in main
assert 'else AX_MatchStep(&ax_match,j1,j2);' in main
# Keep the hardware-tested UzeVBP timing literals visible and regression-checked.
assert '#define AX_WAIT_200NS() asm volatile' in src
assert 'for(i=0u;i<8u+1u;i++) AX_WAIT_200NS();' in src
assert 'for(j=0u;j<33u+1u;j++) AX_WAIT_200NS();' in src
assert 'if(!((joypad1_status_lo | joypad2_status_lo) & MOUSE_SIGNATURE)) return;' in src
assert 'BTN_MOUSE_LEFT' in src and 'BTN_MOUSE_RIGHT' in src
print('amoebax UzeVBP mouse build contract: OK')

assert 'Wait200ns();' not in src
