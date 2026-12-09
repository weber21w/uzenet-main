#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
TP_DIR="$ROOT_DIR/third_party"

need(){ command -v "$1" >/dev/null 2>&1 || { echo "missing: $1" >&2; exit 1; }; }
need curl

fetch(){
  local url="$1"
  local out="$2"
  mkdir -p "$(dirname "$out")"
  echo "fetch: $url"
  curl -fsSL "$url" -o "$out.tmp"
  mv "$out.tmp" "$out"
}

# uthash (single header)
fetch "https://raw.githubusercontent.com/troydhanson/uthash/master/src/uthash.h" \
  "$TP_DIR/uthash/uthash.h"

# miniz (miniz.c + miniz.h)
fetch "https://raw.githubusercontent.com/richgel999/miniz/master/miniz.h" \
  "$TP_DIR/miniz/miniz.h"
fetch "https://raw.githubusercontent.com/richgel999/miniz/master/miniz.c" \
  "$TP_DIR/miniz/miniz.c"

echo "ok: third_party deps updated"
