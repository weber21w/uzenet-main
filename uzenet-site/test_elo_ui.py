#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parent
index=(ROOT/'index.html').read_text()
app=(ROOT/'app.js').read_text()
account=(ROOT/'account.html').read_text()+(ROOT/'account.js').read_text()
admin=(ROOT/'admin/index.html').read_text()+(ROOT/'admin/admin.js').read_text()
scores=(ROOT/'scores.html').read_text()+(ROOT/'scores.js').read_text()
assert '/scores.html' in index and '/api/scores' in app
assert 'Game ratings' in account and '/api/account/elo' in account
assert 'Per-game Elo' in admin and '/api/admin/elo' in admin and '/api/admin/elo-history/' in admin and 'eloConfigForm' in admin
assert '/api/elo/' in scores and 'W-L-D' in scores
print('PASS: public, account, and admin Elo UI contracts')
