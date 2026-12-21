#!/bin/sh
# builds and runs setups.c: setups.sh WORK_DIR
sed -e 's/escape\.c/setups.c/g' -e 's/\/escape"/\/setups"/g' "$(dirname "$0")/escape.sh" > "$1/run.sh"
sed -i "s|^T=.*; W=|T='$(cd "$(dirname "$0")" && pwd)'; W=|" "$1/run.sh"
sh "$1/run.sh" "$1"
