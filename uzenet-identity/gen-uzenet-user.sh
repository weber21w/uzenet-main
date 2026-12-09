#!/usr/bin/env bash
set -euo pipefail

cat >&2 <<'EOF'
The CSV user generator has been retired.

Create a human-approved console invitation instead:
  sudo uzenet-account invite DISPLAY_NAME

Send the one-time UZEN-.... code to the user by forum PM. The user enters it in
UNTool; UzeNet creates the pending account/device and activates it only after
the newly installed TLS client certificate proves possession.

For administrative changes use:
  sudo uzenet-account --help
EOF
exit 1
