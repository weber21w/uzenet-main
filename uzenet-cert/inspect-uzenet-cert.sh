#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
if [[ $# -ne 1 ]]; then
	echo "usage: $0 UZCERT.BIN" >&2
	exit 2
fi
exec python3 "$SCRIPT_DIR/../uzenet-api/esp_cert.py" inspect "$1"
