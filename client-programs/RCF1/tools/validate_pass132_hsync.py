from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'videoModeRcProAm/videoModeRcProAmSpiVramKernelGlue.s').read_text()
checks={
    'pass132 marker':'pass 132' in s,
    'entry subtracts 60':'WAIT r16,(1345 - 60)' in s,
    'no stock 57-cycle prerender wait':'281 - AUDIO_OUT_HSYNC_CYCLES' not in s,
    'no post-hsync clr before renderer':'rcall hsync_pulse\n\n    /* update_sound returns 60 clocks later' in s,
    'two-cycle filler reduction':'use LPM+NOP (4)' in s and '    lpm\n    nop\n\n    ld   r16,Y+' in s,
    'post-render baseline retained':'WAIT r19,68 - CENTER_ADJUSTMENT' in s,
}
failed=[k for k,v in checks.items() if not v]
for k,v in checks.items(): print(('PASS' if v else 'FAIL')+': '+k)
if failed: raise SystemExit(1)
print(f'PASS: {len(checks)} pass132 HSync compensation checks')
