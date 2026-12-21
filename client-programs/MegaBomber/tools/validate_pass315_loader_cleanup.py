from pathlib import Path
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile').read_text()
assert 'Makefile.loader' in mk
line=next(x for x in mk.splitlines() if x.startswith('LEGACY_LOADER_ARTIFACTS ='))
assert 'Makefile.load*' not in line, line
assert 'Makefile.loadingtest' not in line, line
assert (root/'default/Makefile.loadingtest').exists(), 'diagnostic Makefile.loadingtest must remain present'
assert "-name '[[]MB4MAP*.UZE]' -delete" in mk
print('PASS: legacy loader cleanup preserves Makefile.loadingtest and removes bracketed map debris')
