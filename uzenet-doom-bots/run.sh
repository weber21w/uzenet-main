#!/bin/sh
set -eu
: "${DOOM_BOT_SERVER:?Set DOOM_BOT_SERVER}"
: "${DOOM_BOT_CERT:?Set DOOM_BOT_CERT}"
: "${DOOM_BOT_KEY:?Set DOOM_BOT_KEY}"
base=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
set -- --server "$DOOM_BOT_SERVER" --port "${DOOM_BOT_PORT:-34567}" \
    --cert "$DOOM_BOT_CERT" --key "$DOOM_BOT_KEY" \
    --bundle "${DOOM_BOT_BUNDLE:-$base/MEGADOOM.UZE}" \
    --modules "${DOOM_BOT_MODULES:-$base/modules}" \
    --max-bots "${DOOM_BOT_MAX_BOTS:-3}" --max-games "${DOOM_BOT_MAX_GAMES:-8}"
if [ -n "${DOOM_BOT_CA:-}" ]; then set -- "$@" --ca "$DOOM_BOT_CA"; fi
exec "$base/uzenet-doom-bots" "$@"
