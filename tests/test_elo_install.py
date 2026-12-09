#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
installer=(ROOT/'install-uzenet-core.sh').read_text()
maintenance=(ROOT/'uzenet-maintenance.py').read_text()
schema=(ROOT/'uzenet-api/schema.sql').read_text()
unit=(ROOT/'uzenet-score/install-uzenet-score.sh').read_text()
for needle in [
    'make -C "$SCRIPT_DIR/uzenet-score" clean all test',
    '"$SCRIPT_DIR/uzenet-score/" /opt/uzenet/uzenet-score/',
    'uzenet-score.service',
    'ExecStart=/usr/bin/python3 /opt/uzenet/uzenet-score/server.py',
]:
    assert needle in installer, f'missing unified score install contract: {needle}'
assert '"uzenet-score.service"' in maintenance, 'backup/restore service-state set omitted score service'
for table in ('elo_game_config','elo_ratings','elo_matches','highscore_boards','highscores'):
    assert f'CREATE TABLE IF NOT EXISTS {table}' in schema, f'API schema omitted {table}'
for needle in ('User=uzenet','ProtectSystem=strict','ReadWritePaths=/run/uzenet /var/lib/uzenet','UZENET_ROOM_SOCKET=/run/uzenet/room.sock'):
    assert needle in unit, f'score unit missing hardening/runtime contract: {needle}'
assert 'highscore_core.py' in unit, 'standalone score installer omitted high-score core'
print('PASS: unified installer, schema, service hardening, and backup lifecycle include Elo + high scores')
