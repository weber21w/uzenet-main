#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
TP_DIR="$ROOT_DIR/third_party"

need(){ command -v "$1" >/dev/null 2>&1 || { echo "missing: $1" >&2; exit 1; }; }
need curl
need python3

fetch(){
  local url="$1"
  local out="$2"
  mkdir -p "$(dirname "$out")"
  echo "fetch: $url"
  curl -fsSL "$url" -o "$out.tmp"
  mv "$out.tmp" "$out"
}

# Pin releases so a fresh fetch does not change the dependency APIs.
fetch "https://raw.githubusercontent.com/troydhanson/uthash/v2.3.0/src/uthash.h" \
  "$TP_DIR/uthash/uthash.h"

# Modern miniz is split across several files. Produce its static amalgamation,
# following upstream's AMALGAMATE_SOURCES recipe, for our two-file build.
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT
for file in miniz.h miniz_common.h miniz_tdef.h miniz_tinfl.h miniz_zip.h \
            miniz.c miniz_tdef.c miniz_tinfl.c miniz_zip.c; do
  fetch "https://raw.githubusercontent.com/richgel999/miniz/3.0.2/$file" "$stage/$file"
done
python3 - "$stage" "$TP_DIR/miniz" <<'PY'
from pathlib import Path
import sys

stage, output = map(Path, sys.argv[1:])
output.mkdir(parents=True, exist_ok=True)
headers = ('miniz', 'miniz_common', 'miniz_tdef', 'miniz_tinfl', 'miniz_zip')
sources = ('miniz', 'miniz_tdef', 'miniz_tinfl', 'miniz_zip')
for suffix, names in (('h', headers), ('c', sources)):
    text = '\n'.join((stage / f'{name}.{suffix}').read_text() for name in names)
    for name in (*headers, 'miniz_export'):
        text = text.replace(f'#include "{name}.h"', '')
    prefix = '#ifndef MINIZ_EXPORT\n#define MINIZ_EXPORT\n#endif\n' if suffix == 'h' else '#include "miniz.h"\n'
    (output / f'miniz.{suffix}').write_text(prefix + text)
PY

echo "ok: third_party deps updated"
