#!/bin/sh
# Run the client ROM with the existing uzenet.us developer certificate.
set -eu
script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec python3 "$script_dir/run-radio.py" "$@"
