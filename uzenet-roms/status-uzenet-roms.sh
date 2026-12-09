#!/usr/bin/env bash
set -euo pipefail
systemctl --no-pager --full status uzenet-roms.service || true
echo
echo 'Official updater-compatible ROMs:'
sqlite3 /var/lib/uzenet/accounts.db \
  "SELECT room_rom_id || '  build ' || build || '  ' || file_name || '  ' || version FROM official_roms WHERE published=1 AND lower(file_name) LIKE '%.uze' ORDER BY title,room_rom_id;" \
  2>/dev/null || echo 'Official ROM database unavailable.'

echo
echo 'Recent client build checks:'
python3 - <<'PY'
import json
from pathlib import Path
p = Path('/run/uzenet/roms-status.json')
try:
    value = json.loads(p.read_text(encoding='utf-8'))
except Exception:
    print('Updater live snapshot unavailable.')
else:
    print('Room link:', 'up' if value.get('room_connected') else 'down', ' total checks:', value.get('checks_total', 0))
    checks = sorted(value.get('checks', []), key=lambda item: item.get('checked_at', 0), reverse=True)
    if not checks:
        print('No recent client checks.')
    for item in checks[:20]:
        print(f"uid {item.get('uid', 0):5}  {item.get('room_rom_id', '????????')}  "
              f"client {item.get('client_build', 0)} / official {item.get('official_build', 0)}  "
              f"{item.get('result', 'unknown')}")
PY
