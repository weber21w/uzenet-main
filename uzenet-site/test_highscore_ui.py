#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parent
scores=(ROOT/'scores.html').read_text()+(ROOT/'scores.js').read_text()
account=(ROOT/'account.html').read_text()+(ROOT/'account.js').read_text()
admin=(ROOT/'admin/index.html').read_text()+(ROOT/'admin/admin.js').read_text()
assert 'High Scores' in scores and 'highscore_boards' in scores and '/api/highscores/' not in scores  # summary API is enough for public top rows
assert 'High scores' in account and '/api/account/highscores' in account and 'highscoreList' in account
assert 'High-score boards' in admin and '/api/admin/highscores' in admin and '/api/admin/highscore-history/' in admin and 'highscoreConfigForm' in admin
assert 'Higher is better' in admin and 'Lower is better' in admin
print('PASS: public, account, and admin high-score UI contracts')
