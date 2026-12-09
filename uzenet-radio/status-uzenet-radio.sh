#!/usr/bin/env bash
set -u

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
HEALTH_FILE="${UZENET_RADIO_HEALTH_FILE:-/var/lib/uzenet-radio/station-health.tsv}"

version="$(awk '/^#define[[:space:]]+UZENET_RADIO_PROTOCOL_VERSION[[:space:]]+/ {gsub(/[uU]/,"",$3); print $3; exit}' "$SCRIPT_DIR/uzenet-radio-protocol.h")"
features="$(awk '/^#define[[:space:]]+UZENET_RADIO_FEATURE_ALL[[:space:]]+/ {gsub(/[uU]/,"",$3); print $3; exit}' "$SCRIPT_DIR/uzenet-radio-protocol.h")"
printf 'UzeNet Radio protocol: v%s, features %s\n\n' "${version:-?}" "${features:-?}"

echo '▶ Radio service'
systemctl --no-pager --full status uzenet-radio.service || service_rc=$?
service_rc=${service_rc:-0}

echo
echo '▶ Station-health timer'
systemctl --no-pager --full status uzenet-radio-health.timer || true

echo
echo '▶ Curated station health'
if [[ -r "$HEALTH_FILE" ]]; then
    generated="$(sed -n 's/^# generated_unix=//p' "$HEALTH_FILE" | head -n 1)"
    read -r healthy unhealthy total < <(
        awk -F '\t' '
            $0 !~ /^#/ && NF >= 6 { total++; if ($1 + 0) healthy++; else unhealthy++ }
            END { printf "%u %u %u\n", healthy + 0, unhealthy + 0, total + 0 }
        ' "$HEALTH_FILE"
    )
    printf 'file: %s\n' "$HEALTH_FILE"
    printf 'generated_unix: %s\n' "${generated:-unknown}"
    printf 'stations: %s healthy, %s unhealthy, %s total\n' "$healthy" "$unhealthy" "$total"
else
    printf 'health file not readable yet: %s\n' "$HEALTH_FILE"
fi

exit "$service_rc"

echo
echo '▶ Live dashboard/control'
if [[ -r /run/uzenet/radio-status.json ]]; then
    python3 - <<'PY'
import json
from pathlib import Path
try:
    value=json.loads(Path('/run/uzenet/radio-status.json').read_text())
    print('sessions:', len(value.get('sessions', [])), 'room link:', 'up' if value.get('room_connected') else 'down')
except Exception:
    print('Radio live snapshot unreadable.')
PY
else
    echo 'Radio live snapshot unavailable.'
fi
printf 'Admin control socket: ' 
[[ -S /run/uzenet/radio-control.sock ]] && echo ready || echo unavailable
