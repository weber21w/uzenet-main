#!/usr/bin/env bash
set -euo pipefail
game_default_dir="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
cuex_emulator="${CUEX_EMULATOR:-$game_default_dir/../../../../cuzebox-ex/cuzebox}"
exec "$cuex_emulator" "$game_default_dir/DIGDUG-ARCADE-128K.uze"
