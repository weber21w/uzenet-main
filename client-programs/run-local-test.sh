#!/usr/bin/env bash
# Run under Linux/WSL; all generated credentials and logs stay in a new build dir.
set -euo pipefail
here="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
server_root="$(cd -- "$here/.." && pwd)"
drive_root="$(cd -- "$server_root/.." && pwd)"
emulator_root="${CUZEBOX_ROOT:-$drive_root/cuzebox-dev-green-led/cuzebox-ex-main}"
emulator="${CUZEBOX_EXE:-$emulator_root/_obj_/uzenet/linux-release/cuzebox}"
client=sfa2
extra=()
while (($#)); do
    case "$1" in
        --client) client="${2:?--client needs sfa2 or uzespy}"; shift 2 ;;
        --headless) extra+=(--headless); shift ;;
        -h|--help)
            echo "Usage: bash $0 [--client sfa2|uzespy] [--headless]"
            echo "Optional environment: CUZEBOX_ROOT, CUZEBOX_EXE, UZEBOX_ROOT, UZENET_TEST_WORK"
            exit 0 ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
done
case "$client" in
    sfa2)
        rom="${UZEBOX_ROOT:-$drive_root/uzebox-master}/demos/SFA2/default/SFA2.uze"
        players=2; baud=115200 ;;
    uzespy)
        rom="$here/UzeSpy/default/UzeSpy.uze"
        players=1; baud=9600
        echo "UzeSpy development mode: Room/Identity only; radio/updater services are not started."
        ;;
    *) echo "Unknown client: $client" >&2; exit 2 ;;
esac
for file in "$emulator_root/tools/uzenet_local.py" "$emulator" "$rom"; do
    if [[ ! -f "$file" ]]; then
        echo "Required file not found: $file" >&2
        echo "Build CUzeboxEX for Linux with FLAG_OPENSSL=1, or set CUZEBOX_ROOT/CUZEBOX_EXE." >&2
        exit 1
    fi
done
work="${UZENET_TEST_WORK:-$server_root/build/local-network/$(date +%Y%m%d-%H%M%S)-$$}"
echo "Starting $client; test files: $work"
if [[ "$client" == sfa2 ]]; then
    echo "Select Uzenet in both SFA2 instances."
fi
echo "Ctrl+C in this terminal stops the setup."
exec python3 "$emulator_root/tools/uzenet_local.py" \
    --server-root "$server_root" --work-dir "$work" \
    --emulator "$emulator" --rom "$rom" --players "$players" --baud "$baud" \
    "${extra[@]}"
