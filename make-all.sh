#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
cd "$SCRIPT_DIR"

INSTALL_DEPS=0
CHECK_DEPS=0

usage(){
	cat <<'USAGE'
Usage: ./make-all.sh [--install-deps | --check-deps]

Options:
  --install-deps  Install all UzeNet build/release dependencies before building.
                  This includes the Ubuntu ISO tools and magic-wormhole.
  --check-deps    Verify dependency packages are installed, then build.
  -h, --help      Show this help.

Notes:
  Dependency packages are maintained centrally in dependencies.txt.
  QEMU/OVMF are intentionally optional; they are only needed for VM ISO boot tests.
USAGE
}

while [[ $# -gt 0 ]]; do
	case "$1" in
		--install-deps) INSTALL_DEPS=1 ;;
		--check-deps) CHECK_DEPS=1 ;;
		-h|--help) usage; exit 0 ;;
		*) echo "ERROR: unknown option: $1" >&2; usage >&2; exit 2 ;;
	esac
	shift
done

if (( INSTALL_DEPS && CHECK_DEPS )); then
	echo "ERROR: --install-deps and --check-deps are mutually exclusive" >&2
	exit 2
fi

if (( INSTALL_DEPS )); then
	./install-dependencies.sh
elif (( CHECK_DEPS )); then
	./install-dependencies.sh --check
fi

echo "[*] Running make in all subdirectories..."

make all

echo "[✓] All builds completed."
