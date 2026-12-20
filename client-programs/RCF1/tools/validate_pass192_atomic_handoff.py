from pathlib import Path
s=Path(__file__).resolve().parents[1].joinpath('RcProAm.c').read_text()
start=s.index('/* Publish the first complete gameplay frame only on a clean field edge.')
end=s.index('    for(;;){', start)
b=s[start:end]
required=[
    'WaitFreshVsync();',
    'uint8_t handoff_sreg=SREG;',
    'cli();',
    'SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);',
    'RcProAmVmSetDiagnostic(0);',
    'RcProAmVmSetReady(1);',
    'm18_loading_raster=0u;',
    'SREG=handoff_sreg;'
]
for t in required:
    assert t in b, t
assert b.index('cli();') < b.index('SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);')
assert b.index('SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);') < b.index('RcProAmVmSetReady(1);')
assert b.index('RcProAmVmSetReady(1);') < b.index('m18_loading_raster=0u;')
assert b.index('m18_loading_raster=0u;') < b.index('SREG=handoff_sreg;')
# No second load-mode reset is allowed between frame construction and handoff.
pre=s[s.index('M18ProcessSprites(sprites,TEST_CAR_COUNT);'):start]
assert 'M18AudioEnterLoadMode();' not in pre
print('PASS: Pass192 atomic loading->gameplay raster handoff contract')
