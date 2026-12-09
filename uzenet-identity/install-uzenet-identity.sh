#!/usr/bin/env bash
set -euo pipefail

cat >&2 <<'EOF'
Identity now depends on the shared SQLite account database, generated secrets,
and registration API. Install the supported stack from the repository root:

  sudo ./install-uzenet-core.sh --domain HOSTNAME --cert-email ADDRESS
EOF
exit 1
