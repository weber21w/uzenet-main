from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text()
p=(R/'previewstream.c').read_text()
h=(R/'previewstream.h').read_text()
b=(R/'tools/build_uze_bundle.py').read_text()
m=(R/'default/Makefile').read_text()
s=(R/'data/strings.inc').read_text()
t=(R/'data/SETUP.DAT').read_bytes()
assert len(t)==30*22+32*64==2708
assert 'SetupPrepareVram();' in g
setup=g[g.index('void SetupMenu(){'):g.index('static void MapSelectPregameJingle')]
assert 'DrawMenu(4,1,21,20);' not in setup
assert 'CompPrint(9,0,strBattleSetup);' not in setup
assert 'FillScreen(BLANKT);' not in setup[setup.index('setup_redraw:'):]
assert 'PreviewSpiRead(SETUP_TEMPLATE_SPI_BASE,vram,SETUP_TEMPLATE_BYTES);' in p
assert '#define SETUP_TEMPLATE_SPI_BASE MB_BUNDLE_SETUP_SPI_BASE' in h
assert 'SETUP_SLOT = 6 * SECTOR' in b
assert 'out += fit(a.setup, SETUP_SLOT' in b
assert 'SETUP_PREVIEW_INDEX' not in b and 'SETUP_OFFSET' not in b
assert "ap.add_argument('--setup', type=Path, required=True)" in b
assert '--setup SETUP.DAT' in m
for name in ('strBattleSetup','strCpuLevel','strRound','strBlitz','strTime','strGhost','str1P','str2P','str3P','str4P'):
    assert name not in s
# Verify key precomputed bytes: blank ROM tile, panel corners, and title glyphs.
assert t[0]==36
assert t[1*30+4]==37 and t[1*30+25]==38
assert t[21*30+4]==40 and t[21*30+25]==39
# BATTLE SETUP at x=9,y=0; B=7, A=6, T=25.
assert t[9]==7 and t[10]==6 and t[11]==25
print('PASS: Battle Setup static VRAM and pre-expanded font share a dedicated six-sector SPI slot')
